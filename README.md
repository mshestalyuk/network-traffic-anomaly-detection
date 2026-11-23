# Traffic change detection (C10)

Detects changes in the distribution of a network-traffic feature (packet length or inter-arrival time) over successive time windows. Each window's histogram is compared with a fixed reference profile built from a separate stable fragment. An alarm is raised when the L1 distance between normalised histograms exceeds a threshold.

Four implementations share one core (`include/tcd`, `src/common`) and produce identical output:

| Target     | Parallelism                                                          |
|------------|----------------------------------------------------------------------|
| `tcd_seq`  | sequential reference                                                 |
| `tcd_omp`  | OpenMP: windows in parallel, compare stage after all counting is done |
| `tcd_mpi`  | MPI: contiguous window blocks per rank + overlap for sliding windows, ordered gather |
| `tcd_cuda` | CUDA: shared-memory histogram kernel + L1 kernel, each stage timed   |

## Requirements

- C++17 compiler (GCC ≥ 9 / Clang ≥ 10) with OpenMP
- CMake ≥ 3.24
- OpenMPI or MPICH (`mpicxx`, `mpirun`)
- CUDA Toolkit (optional; `tcd_cuda` is skipped if `nvcc` is not found)
- [uv](https://docs.astral.sh/uv/) for the Python tools

## 1. Building

```bash
cmake -S . -B build
cmake --build build -j
```

Disable a version with e.g. `-DTCD_WITH_CUDA=OFF`.

## 2. Generating data

```bash
uv run tools/generate.py                      # 1M records, default scenario
uv run tools/generate.py --records 20000000   # bigger stream for benchmarks
```

Writes to `data/`:

- `reference.csv` – baseline-only fragment → reference profile
- `stream.csv` – ordered records with one sudden change and one gradual drift
- `ground_truth.json` – where the changes are (records and timestamps)

CSV format: `timestamp,length,iat` (seconds, bytes, milliseconds).

## 3. Running

```bash
build/tcd_seq --stream data/stream.csv --reference data/reference.csv --out results/seq.csv
OMP_NUM_THREADS=8 build/tcd_omp --stream data/stream.csv --reference data/reference.csv --out results/omp.csv
mpirun -np 4 build/tcd_mpi --stream data/stream.csv --reference data/reference.csv --out results/mpi.csv
build/tcd_cuda --stream data/stream.csv --reference data/reference.csv --out results/cuda.csv
```

Main options (`--help` for all):

```bash
--feature length|iat   # histogrammed feature
--window 1000          # records per window
--step 250             # sliding windows (default: step = window, tumbling)
--bins 32 --lo 0 --hi 1600
--threshold 0.3        # L1 in [0, 2]
--bench-csv results/bench.csv
```

Output CSV: `window,first_record,last_record,t_start,t_end,distance,alarm`.

## 4. Checking and evaluating

```bash
scripts/check_consistency.sh --window 1000 --step 250    # all versions == seq
uv run tools/evaluate.py results/seq.csv --threshold 0.3 --plot results/plot.png
```

`evaluate.py` reports detection delay (records and seconds) per event and false alarms per minute of normal traffic.

## 5. Benchmarks

```bash
uv run tools/generate.py --records 20000000
WINDOWS="250 1000 4000" THREADS="1 2 4 8" RANKS="1 2 4" scripts/bench.sh
```

Each run appends a row to `results/bench.csv` with stage timings (`t_distribute`, `t_hist`, `t_compare`, `t_collect`) and records/s. Loading the CSV is not timed.

## Project layout

```
include/tcd/       shared headers (types, detector, io, cli, report, timer)
src/common/        shared implementation - one histogram()/l1_distance() for all CPU versions
src/{seq,omp,mpi,cuda}/main.*
tools/             generate.py, evaluate.py, compare.py
scripts/           check_consistency.sh, bench.sh
data/, results/    generated, git-ignored
```

## Roadmap

- [x] One feature, fixed windows, fixed reference profile
- [ ] OpenMP variant 2: parallelism inside a window (per-thread histograms + reduction)
- [ ] OpenCL version if no NVIDIA GPU is available
- [ ] Report: delay vs window size, false alarms/unit time, records/s, speed-up charts
- [ ] Second feature (`iat`) or adaptive profile + analysis of whether updating masks the gradual incident
- [ ] Extension: adaptive windows vs. delay at equal false-alarm rate; traffic from different days
