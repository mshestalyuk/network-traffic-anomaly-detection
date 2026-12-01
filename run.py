import argparse
import csv
import json
import os
import subprocess
import sys
from pathlib import Path

import matplotlib
import numpy as np

matplotlib.use("Agg")
import matplotlib.pyplot as plt

ROOT = Path(__file__).parent.resolve()
DATA = ROOT / "data"
RESULTS = ROOT / "results"
BUILD = ROOT / "build"

RATE = 20000
REF_RECORDS = 200000

NORMAL = [(0.45, "normal", 66, 8), (0.15, "uniform", 100, 600), (0.40, "normal", 1460, 30)]
FLOOD = [(0.95, "normal", 60, 3), (0.05, "normal", 1460, 30)]
DRIFT = [(0.25, "normal", 66, 8), (0.55, "uniform", 400, 900), (0.20, "normal", 1460, 30)]


def packet_lengths(rng, n, mix):
    weights = np.array([m[0] for m in mix])
    which = rng.choice(len(mix), size=n, p=weights / weights.sum())
    lengths = np.empty(n)
    for k, (_, dist, a, b) in enumerate(mix):
        idx = which == k
        if dist == "normal":
            lengths[idx] = rng.normal(a, b, idx.sum())
        else:
            lengths[idx] = rng.uniform(a, b, idx.sum())
    return np.clip(lengths, 40, 1514).round()


def save_csv(path, ts, lengths, iat):
    np.savetxt(path, np.column_stack([ts, lengths, iat * 1000]), delimiter=",",
               fmt=["%.6f", "%.0f", "%.6f"], header="timestamp,length,iat", comments="")


def generate(n, seed):
    rng = np.random.default_rng(seed)
    DATA.mkdir(exist_ok=True)

    iat = rng.exponential(1 / RATE, REF_RECORDS)
    save_csv(DATA / "reference.csv", np.cumsum(iat), packet_lengths(rng, REF_RECORDS, NORMAL), iat)

    flood_start, flood_end = int(0.30 * n), int(0.35 * n)
    drift_start, drift_peak, drift_end = int(0.60 * n), int(0.75 * n), int(0.85 * n)

    p_flood = np.zeros(n)
    p_flood[flood_start:flood_end] = 1
    p_drift = np.zeros(n)
    p_drift[drift_start:drift_peak] = np.linspace(0, 1, drift_peak - drift_start, endpoint=False)
    p_drift[drift_peak:drift_end] = 1

    u = rng.random(n)
    lengths = packet_lengths(rng, n, NORMAL)
    flood = u < p_flood
    lengths[flood] = packet_lengths(rng, flood.sum(), FLOOD)
    drift = ~flood & (u < p_drift)
    lengths[drift] = packet_lengths(rng, drift.sum(), DRIFT)

    iat = rng.exponential(1 / (RATE * (1 + 2 * p_flood)))
    ts = np.cumsum(iat)
    save_csv(DATA / "stream.csv", ts, lengths, iat)

    truth = {
        "records": n,
        "seed": seed,
        "duration_s": ts[-1],
        "events": [
            {"type": "sudden", "start_record": flood_start, "end_record": flood_end - 1,
             "start_time": ts[flood_start], "end_time": ts[flood_end - 1]},
            {"type": "gradual", "start_record": drift_start, "end_record": drift_end - 1,
             "start_time": ts[drift_start], "end_time": ts[drift_end - 1]},
        ],
    }
    with open(DATA / "ground_truth.json", "w") as f:
        json.dump(truth, f, indent=2, default=float)
    print(f"generated {n} records (seed {seed})")


def prepare_data(records, seed):
    truth_file = DATA / "ground_truth.json"
    if truth_file.exists() and (DATA / "stream.csv").exists():
        truth = json.loads(truth_file.read_text())
        if truth["records"] == records and truth["seed"] == seed:
            return
    generate(records, seed)


def call(cmd, threads=None):
    env = dict(os.environ)
    if threads:
        env["OMP_NUM_THREADS"] = str(threads)
    if subprocess.run([str(c) for c in cmd], cwd=ROOT, env=env).returncode != 0:
        sys.exit("command failed: " + " ".join(str(c) for c in cmd))


def run_detector(version, workers, args, window, out, bench_csv=None):
    exe = BUILD / ("tcd_" + version)
    if not exe.exists():
        print(f"tcd_{version} is not built, skipping")
        return False

    cmd = [exe, "--stream", DATA / "stream.csv", "--reference", DATA / "reference.csv",
           "--window", window, "--threshold", args.threshold, "--out", out]
    if args.step:
        cmd += ["--step", args.step]
    if bench_csv:
        cmd += ["--bench-csv", bench_csv]

    if version == "mpi":
        call(["mpirun", "--oversubscribe", "-np", workers] + cmd, threads=1)
    else:
        call(cmd, threads=workers)
    return True


def read_results(path):
    rows = []
    with open(path) as f:
        for r in csv.DictReader(f):
            rows.append({
                "first": int(r["first_record"]),
                "last": int(r["last_record"]),
                "t_end": float(r["t_end"]),
                "distance": float(r["distance"]),
                "alarm": r["alarm"] == "1",
            })
    return rows


def same_results(a, b):
    if len(a) != len(b):
        return False
    for x, y in zip(a, b):
        if x["first"] != y["first"] or x["alarm"] != y["alarm"]:
            return False
        if abs(x["distance"] - y["distance"]) > 1e-9:
            return False
    return True


def evaluate(rows, threshold):
    truth = json.loads((DATA / "ground_truth.json").read_text())
    events = truth["events"]
    window = rows[0]["last"] - rows[0]["first"] + 1

    for e in events:
        detected = None
        for r in rows:
            if r["alarm"] and r["last"] >= e["start_record"] and r["first"] <= e["end_record"]:
                detected = r
                break
        if detected:
            records = detected["last"] - e["start_record"]
            seconds = detected["t_end"] - e["start_time"]
            print(f"{e['type']}: detected after {records} records ({seconds:.4f} s)")
        else:
            print(f"{e['type']}: missed")

    false_alarms = 0
    for r in rows:
        if not r["alarm"]:
            continue
        near_event = False
        for e in events:
            if r["last"] >= e["start_record"] and r["first"] <= e["end_record"] + window:
                near_event = True
        if not near_event:
            false_alarms += 1

    normal_time = truth["duration_s"]
    for e in events:
        normal_time -= e["end_time"] - e["start_time"]
    print(f"false alarms: {false_alarms} ({false_alarms / (normal_time / 60):.3f} per minute)")

    plt.figure(figsize=(11, 3.5))
    plt.plot([r["t_end"] for r in rows], [r["distance"] for r in rows], lw=0.8, label="L1 distance")
    plt.axhline(threshold, color="red", ls="--", lw=1, label="threshold")
    plt.axvspan(events[0]["start_time"], events[0]["end_time"], color="orange", alpha=0.15, label="sudden")
    plt.axvspan(events[1]["start_time"], events[1]["end_time"], color="green", alpha=0.15, label="gradual")
    plt.xlabel("time [s]")
    plt.ylabel("L1")
    plt.legend(loc="upper left", fontsize=8)
    plt.tight_layout()
    plt.savefig(RESULTS / "plot.png", dpi=150)
    print("plot saved to results/plot.png")


def test(args):
    results = {}
    for version, workers in [("seq", 1), ("omp", args.threads), ("mpi", args.ranks)]:
        out = RESULTS / (version + ".csv")
        if run_detector(version, workers, args, args.window, out):
            results[version] = read_results(out)

    if "seq" not in results:
        sys.exit("tcd_seq is missing")

    ok = True
    for version in ["omp", "mpi"]:
        if version in results:
            if same_results(results["seq"], results[version]):
                print(f"{version} matches seq")
            else:
                print(f"{version} DOES NOT match seq")
                ok = False

    evaluate(results["seq"], args.threshold)
    print("PASS" if ok else "FAIL")
    return 0 if ok else 1


def bench(args):
    bench_csv = RESULTS / "bench.csv"
    for window in args.windows:
        for _ in range(args.repeats):
            run_detector("seq", 1, args, window, os.devnull, bench_csv)
            for t in args.thread_list:
                run_detector("omp", t, args, window, os.devnull, bench_csv)
            for r in args.rank_list:
                run_detector("mpi", r, args, window, os.devnull, bench_csv)
    print("timings saved to results/bench.csv")
    return 0


def main():
    parser = argparse.ArgumentParser(description="build, generate data, run and check all versions")
    parser.add_argument("mode", nargs="?", choices=["test", "bench"], default="test")
    parser.add_argument("--records", type=int, default=1000000)
    parser.add_argument("--seed", type=int, default=42)
    parser.add_argument("--window", type=int, default=1000)
    parser.add_argument("--step", type=int, default=0)
    parser.add_argument("--threshold", type=float, default=0.3)
    parser.add_argument("--threads", type=int, default=4)
    parser.add_argument("--ranks", type=int, default=4)
    parser.add_argument("--no-build", action="store_true")
    parser.add_argument("--windows", type=int, nargs="+", default=[250, 1000, 4000])
    parser.add_argument("--thread-list", type=int, nargs="+", default=[1, 2, 4, 8])
    parser.add_argument("--rank-list", type=int, nargs="+", default=[1, 2, 4])
    parser.add_argument("--repeats", type=int, default=3)
    args = parser.parse_args()

    if not args.no_build:
        call(["cmake", "-S", ROOT, "-B", BUILD, "-DCMAKE_BUILD_TYPE=Release"])
        call(["cmake", "--build", BUILD, "-j"])

    prepare_data(args.records, args.seed)
    RESULTS.mkdir(exist_ok=True)

    if args.mode == "bench":
        return bench(args)
    return test(args)


if __name__ == "__main__":
    sys.exit(main())
