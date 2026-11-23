"""Evaluates detector output against ground truth.

Metrics per event:   detection delay in records and seconds
Global:              false alarms (windows and episodes) per minute of normal traffic
Optional:            --plot results/plot.png  (distance over time, threshold, events)
"""
import argparse
import csv
import json
from pathlib import Path


def load_results(path: Path) -> list[dict]:
    with path.open() as f:
        return [
            {
                "w": int(r["window"]),
                "first": int(r["first_record"]),
                "last": int(r["last_record"]),
                "t_start": float(r["t_start"]),
                "t_end": float(r["t_end"]),
                "d": float(r["distance"]),
                "alarm": r["alarm"] == "1",
            }
            for r in csv.DictReader(f)
        ]


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("results", type=Path)
    ap.add_argument("--truth", type=Path, default=Path("data/ground_truth.json"))
    ap.add_argument("--threshold", type=float, help="only for the plot line")
    ap.add_argument("--plot", type=Path)
    args = ap.parse_args()

    res = load_results(args.results)
    gt = json.loads(args.truth.read_text())
    events = gt["events"]
    if not res:
        raise SystemExit("no windows in results")
    window = res[0]["last"] - res[0]["first"] + 1

    # A window overlapping [start, end + window) is "expected" to alarm:
    # windows straddling the end of an event still contain changed records.
    def in_event(r: dict) -> bool:
        return any(r["last"] >= e["start_record"] and r["first"] <= e["end_record"] + window for e in events)

    print(f"windows={len(res)} window={window} alarms={sum(r['alarm'] for r in res)}")
    for e in events:
        hit = next((r for r in res if r["alarm"] and r["last"] >= e["start_record"]
                    and r["first"] <= e["end_record"]), None)
        if hit is None:
            print(f"  {e['type']:8s} MISSED")
            continue
        d_rec = hit["last"] - e["start_record"]
        d_s = hit["t_end"] - e["start_time"]
        print(f"  {e['type']:8s} detected: delay {d_rec} records / {d_s:.4f} s")

    fa = [r for r in res if r["alarm"] and not in_event(r)]
    # consecutive alarmed windows form one episode
    episodes = sum(1 for k, r in enumerate(fa) if k == 0 or fa[k - 1]["w"] != r["w"] - 1)
    normal_s = gt["duration_s"] - sum(e["end_time"] - e["start_time"] for e in events)
    per_min = 60.0 / normal_s if normal_s > 0 else 0.0
    print(f"  false alarms: {len(fa)} windows, {episodes} episodes "
          f"({len(fa) * per_min:.3f} windows/min, {episodes * per_min:.3f} episodes/min)")

    if args.plot:
        import matplotlib

        matplotlib.use("Agg")
        import matplotlib.pyplot as plt

        fig, ax = plt.subplots(figsize=(11, 3.5))
        ax.plot([r["t_end"] for r in res], [r["d"] for r in res], lw=0.8, label="L1 distance")
        if args.threshold is not None:
            ax.axhline(args.threshold, color="red", ls="--", lw=1, label="threshold")
        for e in events:
            ax.axvspan(e["start_time"], e["end_time"], alpha=0.15,
                       color="orange" if e["type"] == "sudden" else "green", label=e["type"])
        al = [r for r in res if r["alarm"]]
        ax.scatter([r["t_end"] for r in al], [r["d"] for r in al], s=4, color="red", label="alarm", zorder=3)
        ax.set_xlabel("time [s]")
        ax.set_ylabel("L1")
        ax.legend(loc="upper left", fontsize=8)
        fig.tight_layout()
        args.plot.parent.mkdir(parents=True, exist_ok=True)
        fig.savefig(args.plot, dpi=150)
        print(f"plot -> {args.plot}")


if __name__ == "__main__":
    main()
