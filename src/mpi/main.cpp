// MPI version: windows are split into contiguous, time-ordered blocks.
// Each rank receives the records its windows need, including the overlap
// (window - step records) required by sliding windows. Results are gathered
// in rank order, which preserves the original time order.

#include <mpi.h>
#ifdef _OPENMP
#include <omp.h>
#endif

#include <algorithm>
#include <cstdio>
#include <exception>

#include "tcd/cli.hpp"
#include "tcd/detector.hpp"
#include "tcd/io.hpp"
#include "tcd/report.hpp"

using namespace tcd;

namespace {

// Record range [r0, r1) needed by windows [w0, w1).
void record_range(std::size_t w0, std::size_t w1, const Config& cfg, std::size_t& r0, std::size_t& r1) {
    r0 = w0 * cfg.step;
    r1 = (w1 > w0) ? (w1 - 1) * cfg.step + cfg.window : r0;
}

}  // namespace

int main(int argc, char** argv) {
    MPI_Init(&argc, &argv);
    int rank = 0, size = 1;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);

    try {
        Config cfg;
        if (!parse_args(argc, argv, cfg)) { MPI_Finalize(); return 0; }
        const int B = cfg.bins.bins;

        // --- rank 0 loads data and builds the reference profile ------------
        Stream              stream;
        std::vector<double> ref(B);
        unsigned long long  n = 0;
        if (rank == 0) {
            stream = load_stream(cfg.stream_path);
            ref    = reference_profile(load_stream(cfg.reference_path).column(cfg.feature), cfg.bins);
            n      = stream.size();
        }
        MPI_Bcast(&n, 1, MPI_UNSIGNED_LONG_LONG, 0, MPI_COMM_WORLD);
        MPI_Bcast(ref.data(), B, MPI_DOUBLE, 0, MPI_COMM_WORLD);

        const std::size_t nw = num_windows(n, cfg.window, cfg.step);
        std::size_t w0, w1, r0, r1;
        block_range(nw, size, rank, w0, w1);
        record_range(w0, w1, cfg, r0, r1);

        Timings t;
        MPI_Barrier(MPI_COMM_WORLD);
        double t0 = MPI_Wtime();

        // --- distribute records (with overlap) -------------------------------
        std::vector<float> local(r1 - r0);
        if (rank == 0) {
            const auto& x = stream.column(cfg.feature);
            for (int r = 1; r < size; ++r) {
                std::size_t a0, a1, b0, b1;
                block_range(nw, size, r, a0, a1);
                record_range(a0, a1, cfg, b0, b1);
                MPI_Send(x.data() + b0, static_cast<int>(b1 - b0), MPI_FLOAT, r, 0, MPI_COMM_WORLD);
            }
            std::copy(x.begin() + r0, x.begin() + r1, local.begin());
        } else {
            MPI_Recv(local.data(), static_cast<int>(local.size()), MPI_FLOAT, 0, 0,
                     MPI_COMM_WORLD, MPI_STATUS_IGNORE);
        }
        double t1 = MPI_Wtime();
        t.distribute = t1 - t0;

        // --- stage 1: local histograms ----------------------------------------
        const long long my_nw = static_cast<long long>(w1 - w0);
        std::vector<std::uint32_t> counts(static_cast<std::size_t>(my_nw) * B);
#pragma omp parallel for schedule(static)
        for (long long w = 0; w < my_nw; ++w)
            histogram(local.data() + w * cfg.step, cfg.window, cfg.bins, &counts[w * B]);
        double t2 = MPI_Wtime();
        double hist_local = t2 - t1;

        // --- stage 2: distances -----------------------------------------------
        std::vector<double> dist_local(my_nw);
#pragma omp parallel for schedule(static)
        for (long long w = 0; w < my_nw; ++w)
            dist_local[w] = l1_distance(&counts[w * B], cfg.window, ref.data(), B);
        double t3 = MPI_Wtime();
        double cmp_local = t3 - t2;

        // --- gather in rank (= time) order -----------------------------------
        std::vector<int> recvcounts(size), displs(size);
        for (int r = 0; r < size; ++r) {
            std::size_t a0, a1;
            block_range(nw, size, r, a0, a1);
            recvcounts[r] = static_cast<int>(a1 - a0);
            displs[r]     = static_cast<int>(a0);
        }
        std::vector<double> dist(rank == 0 ? nw : 0);
        MPI_Gatherv(dist_local.data(), static_cast<int>(my_nw), MPI_DOUBLE, dist.data(),
                    recvcounts.data(), displs.data(), MPI_DOUBLE, 0, MPI_COMM_WORLD);
        t.collect = MPI_Wtime() - t3;

        // Slowest rank defines stage time.
        MPI_Reduce(&hist_local, &t.histogram, 1, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);
        MPI_Reduce(&cmp_local, &t.compare, 1, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);

        if (rank == 0) {
            const auto results = make_results(dist, stream, cfg);
            write_results(cfg.output_path, results);
            int threads = 1;
#ifdef _OPENMP
            threads = omp_get_max_threads();
#endif
            // workers = ranks; threads per rank go to stdout for hybrid runs
            if (threads > 1) std::printf("[mpi] threads per rank = %d\n", threads);
            report("mpi", size, cfg, n, results, t);
        }
    } catch (const std::exception& e) {
        std::fprintf(stderr, "rank %d error: %s\n", rank, e.what());
        MPI_Abort(MPI_COMM_WORLD, 1);
    }

    MPI_Finalize();
    return 0;
}
