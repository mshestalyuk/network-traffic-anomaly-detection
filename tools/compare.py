"""Checks that several result CSVs are equivalent (same windows, alarms, distances).

Usage: compare.py results/seq.csv results/omp.csv results/mpi.csv ...
The first file is the reference (normally the sequential version).
"""
import csv
import sys

TOL = 1e-9  # GPU may fuse mul+add (FMA) -> last-bit differences in distance


def load(path: str) -> list[tuple[int, int, float, int]]:
    with open(path) as f:
        return [(int(r["window"]), int(r["first_record"]), float(r["distance"]), int(r["alarm"]))
                for r in csv.DictReader(f)]


def main() -> int:
    if len(sys.argv) < 3:
        print(__doc__)
        return 2
    ref_path, *others = sys.argv[1:]
    ref = load(ref_path)
    ok = True
    for path in others:
        rows = load(path)
        if len(rows) != len(ref):
            print(f"FAIL {path}: {len(rows)} windows vs {len(ref)}")
            ok = False
            continue
        bad = [(a, b) for a, b in zip(ref, rows)
               if a[0] != b[0] or a[1] != b[1] or a[3] != b[3] or abs(a[2] - b[2]) > TOL]
        if bad:
            print(f"FAIL {path}: {len(bad)} mismatching windows, first: {bad[0]}")
            ok = False
        else:
            print(f"OK   {path} == {ref_path} ({len(rows)} windows)")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
