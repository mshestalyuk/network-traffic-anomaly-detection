"""Synthetic traffic generator with sudden and gradual distribution changes.

Outputs (in --out-dir):
  reference.csv     stable fragment (baseline only) -> reference profile
  stream.csv        ordered records with injected changes
  ground_truth.json change events (record indices + timestamps)

CSV format: timestamp [s], length [B], iat [ms]
"""
import argparse
import json
from pathlib import Path

import numpy as np

# Packet-length mixtures: (weight, kind, a, b)
#   kind "n" -> Normal(a, b), kind "u" -> Uniform(a, b)
BASELINE = [(0.45, "n", 66, 8), (0.15, "u", 100, 600), (0.40, "n", 1460, 30)]
SUDDEN_ALT = [(0.95, "n", 60, 3), (0.05, "n", 1460, 30)]  # e.g. SYN flood: tiny packets
GRADUAL_ALT = [(0.25, "n", 66, 8), (0.55, "u", 400, 900), (0.20, "n", 1460, 30)]  # drift


def sample_lengths(rng: np.random.Generator, n: int, mix) -> np.ndarray:
    weights = np.array([m[0] for m in mix], dtype=float)
    comp = rng.choice(len(mix), size=n, p=weights / weights.sum())
    out = np.empty(n)
    for k, (_, kind, a, b) in enumerate(mix):
        idx = comp == k
        cnt = int(idx.sum())
        out[idx] = rng.normal(a, b, cnt) if kind == "n" else rng.uniform(a, b, cnt)
    return np.clip(out, 40, 1514).round()


def write_csv(path: Path, ts: np.ndarray, length: np.ndarray, iat_ms: np.ndarray) -> None:
    data = np.column_stack([ts, length, iat_ms])
    np.savetxt(path, data, delimiter=",", fmt=["%.6f", "%.0f", "%.6f"],
               header="timestamp,length,iat", comments="")


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--records", type=int, default=1_000_000, help="stream length")
    ap.add_argument("--ref-records", type=int, default=200_000, help="reference fragment length")
    ap.add_argument("--rate", type=float, default=20_000, help="baseline packets/s")
    ap.add_argument("--seed", type=int, default=42)
    ap.add_argument("--out-dir", type=Path, default=Path("data"))
    # change events as fractions of the stream
    ap.add_argument("--sudden", type=float, nargs=2, default=[0.30, 0.35], metavar=("START", "END"))
    ap.add_argument("--gradual", type=float, nargs=3, default=[0.60, 0.75, 0.85],
                    metavar=("START", "PEAK", "END"),
                    help="linear ramp START->PEAK, hold until END")
    ap.add_argument("--sudden-rate-mult", type=float, default=3.0, help="packet-rate multiplier during sudden change")
    args = ap.parse_args()

    rng = np.random.default_rng(args.seed)
    n = args.records
    args.out_dir.mkdir(parents=True, exist_ok=True)

    # --- reference fragment: baseline only, independent of the stream ------
    ref_iat = rng.exponential(1.0 / args.rate, args.ref_records)
    write_csv(args.out_dir / "reference.csv", np.cumsum(ref_iat),
              sample_lengths(rng, args.ref_records, BASELINE), ref_iat * 1e3)

    # --- per-record probability of drawing from the "changed" distribution
    i = np.arange(n)
    s0, s1 = (int(f * n) for f in args.sudden)
    g0, gp, g1 = (int(f * n) for f in args.gradual)

    p_sudden = ((i >= s0) & (i < s1)).astype(float)
    p_gradual = np.zeros(n)
    p_gradual[g0:gp] = np.linspace(0.0, 1.0, gp - g0, endpoint=False)
    p_gradual[gp:g1] = 1.0

    # --- lengths -------------------------------------------------------------
    u = rng.random(n)
    length = sample_lengths(rng, n, BASELINE)
    m = u < p_sudden
    length[m] = sample_lengths(rng, int(m.sum()), SUDDEN_ALT)
    m = (~m) & (u < p_gradual)
    length[m] = sample_lengths(rng, int(m.sum()), GRADUAL_ALT)

    # --- timing: Poisson arrivals, faster during the sudden event -----------
    rate = args.rate * (1.0 + (args.sudden_rate_mult - 1.0) * p_sudden)
    iat = rng.exponential(1.0 / rate)
    ts = np.cumsum(iat)
    write_csv(args.out_dir / "stream.csv", ts, length, iat * 1e3)

    events = [
        {"type": "sudden", "start_record": s0, "end_record": s1 - 1,
         "start_time": float(ts[s0]), "end_time": float(ts[s1 - 1])},
        {"type": "gradual", "start_record": g0, "peak_record": gp, "end_record": g1 - 1,
         "start_time": float(ts[g0]), "end_time": float(ts[g1 - 1])},
    ]
    gt = {"records": n, "duration_s": float(ts[-1]), "seed": args.seed, "events": events}
    (args.out_dir / "ground_truth.json").write_text(json.dumps(gt, indent=2))

    print(f"wrote {n} records ({ts[-1]:.1f}s) + {args.ref_records} reference records to {args.out_dir}/")
    for e in events:
        print(f"  {e['type']:8s} records {e['start_record']}..{e['end_record']}")


if __name__ == "__main__":
    main()
