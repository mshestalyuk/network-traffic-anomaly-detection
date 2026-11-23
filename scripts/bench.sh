#!/usr/bin/env bash
# Benchmark sweep: thread / rank counts and window sizes.
# Appends rows to results/bench.csv (one row per run).
set -euo pipefail
cd "$(dirname "$0")/.."

BUILD=${BUILD:-build}
OUT=${OUT:-results/bench.csv}
REPEATS=${REPEATS:-3}
WINDOWS=${WINDOWS:-"250 1000 4000"}
THREADS=${THREADS:-"1 2 4 8"}
RANKS=${RANKS:-"1 2 4"}

DATA=(--stream data/stream.csv --reference data/reference.csv --out /dev/null --bench-csv "$OUT")

for w in $WINDOWS; do
  for _ in $(seq "$REPEATS"); do
    "$BUILD/tcd_seq" "${DATA[@]}" --window "$w"

    if [[ -x "$BUILD/tcd_omp" ]]; then
      for t in $THREADS; do
        OMP_NUM_THREADS=$t "$BUILD/tcd_omp" "${DATA[@]}" --window "$w"
      done
    fi
    if [[ -x "$BUILD/tcd_mpi" ]]; then
      for np in $RANKS; do
        OMP_NUM_THREADS=1 mpirun --oversubscribe -np "$np" "$BUILD/tcd_mpi" "${DATA[@]}" --window "$w"
      done
    fi
    if [[ -x "$BUILD/tcd_cuda" ]]; then
      "$BUILD/tcd_cuda" "${DATA[@]}" --window "$w"
    fi
  done
done

echo "results -> $OUT"
