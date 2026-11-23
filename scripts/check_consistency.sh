#!/usr/bin/env bash
# Runs every built version on the same data and checks that outputs match
# the sequential reference. Usage: scripts/check_consistency.sh [extra args]
set -euo pipefail
cd "$(dirname "$0")/.."

BUILD=${BUILD:-build}
NP=${NP:-4}
ARGS=(--stream data/stream.csv --reference data/reference.csv "$@")
mkdir -p results/check

"$BUILD/tcd_seq" "${ARGS[@]}" --out results/check/seq.csv
outs=()

if [[ -x "$BUILD/tcd_omp" ]]; then
  OMP_NUM_THREADS=4 "$BUILD/tcd_omp" "${ARGS[@]}" --out results/check/omp.csv
  outs+=(results/check/omp.csv)
fi
if [[ -x "$BUILD/tcd_mpi" ]]; then
  OMP_NUM_THREADS=1 mpirun --oversubscribe -np "$NP" "$BUILD/tcd_mpi" "${ARGS[@]}" --out results/check/mpi.csv
  outs+=(results/check/mpi.csv)
fi
if [[ -x "$BUILD/tcd_cuda" ]]; then
  "$BUILD/tcd_cuda" "${ARGS[@]}" --out results/check/cuda.csv
  outs+=(results/check/cuda.csv)
fi

uv run tools/compare.py results/check/seq.csv "${outs[@]}"
