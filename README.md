# Traffic change detection (C10)

Detects changes in the distribution of a network-traffic feature (packet length or inter-arrival time) over successive time windows. Each window's histogram is compared with a fixed reference profile built from a separate stable fragment. An alarm is raised when the L1 distance between normalised histograms exceeds a threshold.

Three implementations share one core (`include/tcd`, `src/common`) and produce identical output:

| Target     | Parallelism                                                          |
|------------|----------------------------------------------------------------------|
| `tcd_seq`  | sequential reference                                                 |
| `tcd_omp`  | OpenMP: windows in parallel, compare stage after all counting is done |
| `tcd_mpi`  | MPI: contiguous window blocks per rank + overlap for sliding windows, ordered gather |

## Requirements

- C++17 compiler (GCC ≥ 9 / Clang ≥ 10) with OpenMP; on macOS: `brew install libomp open-mpi cmake` (libomp is found automatically)
- CMake ≥ 3.24
- OpenMPI or MPICH (`mpicxx`, `mpirun`)
- [uv](https://docs.astral.sh/uv/) for `run.py` (numpy, matplotlib)

## 1. Building

```bash
cmake -S . -B build
cmake --build build -j
```

## 2. Running everything

One command builds the project, generates data, runs every version, checks that
the parallel outputs equal the sequential one, and evaluates detection quality:

```bash
uv run run.py
```

Steps: build → generate `data/` (reused if `--records`/`--seed` match) → run seq, omp,
mpi → check each against seq (exit code 1 on mismatch) → detection delay, false
alarms/min and `results/plot.png`.

Common options (`uv run run.py --help` for all):

```bash
uv run run.py --window 500 --step 250      # sliding windows
uv run run.py --threshold 0.2
uv run run.py --threads 8 --ranks 2
uv run run.py --records 5000000 --seed 7   # data is regenerated when these change
uv run run.py --no-build                   # reuse existing binaries
```

Generated data: `timestamp,length,iat` (seconds, bytes, milliseconds), one sudden
change (30-35% of the stream) and one gradual drift (60-85%).
Per-window output: `window,first_record,last_record,t_start,t_end,distance,alarm`.

## 3. Benchmarks

```bash
uv run run.py bench --records 20000000
uv run run.py bench --records 20000000 --windows 250 1000 4000 --thread-list 1 2 4 8 --rank-list 1 2 4
```

Each run appends a row to `results/bench.csv` with stage timings (`t_distribute`,
`t_hist`, `t_compare`, `t_collect`) and records/s. Loading the CSV is not timed.

## Running a detector by hand

```bash
build/tcd_seq --stream data/stream.csv --reference data/reference.csv --out results/seq.csv
OMP_NUM_THREADS=8 build/tcd_omp --stream data/stream.csv --reference data/reference.csv --out results/omp.csv
mpirun -np 4 build/tcd_mpi --stream data/stream.csv --reference data/reference.csv --out results/mpi.csv
```

## Project layout

```
include/tcd/       shared headers (types, detector, io, cli, report, timer)
src/common/        shared implementation - one histogram()/l1_distance() for all versions
src/cli/           command-line parsing (cli.cpp)
src/{seq,omp,mpi}/main.cpp
run.py             build + generate + run + check + evaluate / bench
data/, results/    generated, git-ignored
```

## Roadmap

- [x] One feature, fixed windows, fixed reference profile
- [ ] OpenMP variant 2: parallelism inside a window (per-thread histograms + reduction)
- [ ] Report: delay vs window size, false alarms/unit time, records/s, speed-up charts
- [ ] Second feature (`iat`) or adaptive profile + analysis of whether updating masks the gradual incident
- [ ] Extension: adaptive windows vs. delay at equal false-alarm rate; traffic from different days
