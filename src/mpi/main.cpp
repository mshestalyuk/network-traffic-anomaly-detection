#include <mpi.h>
#ifdef _OPENMP
#include <omp.h>
#endif

#include <cstdio>
#include <exception>

#include "tcd/cli.hpp"
#include "tcd/detector.hpp"
#include "tcd/io.hpp"
#include "tcd/report.hpp"

using namespace tcd;

static void record_range(std::size_t w0, std::size_t w1, const Config& cfg, std::size_t& r0, std::size_t& r1) {
    r0 = w0 * cfg.step;
    r1 = w1 > w0 ? (w1 - 1) * cfg.step + cfg.window : r0;
}

int main(int argc, char** argv) {
    MPI_Init(&argc, &argv);
    int rank, size;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);

    try {
        Config cfg;
        if (!parse_args(argc, argv, cfg)) {
            MPI_Finalize();
            return 0;
        }
        int B = cfg.bins.bins;

        Stream stream;
        std::vector<double> ref(B);
        unsigned long long n = 0;
        if (rank == 0) {
            stream = load_stream(cfg.stream_path);
            ref = reference_profile(load_stream(cfg.reference_path).column(cfg.feature), cfg.bins);
            n = stream.size();
        }
        MPI_Bcast(&n, 1, MPI_UNSIGNED_LONG_LONG, 0, MPI_COMM_WORLD);
        MPI_Bcast(ref.data(), B, MPI_DOUBLE, 0, MPI_COMM_WORLD);

        std::size_t nw = num_windows(n, cfg.window, cfg.step);
        std::size_t w0, w1, r0, r1;
        block_range(nw, size, rank, w0, w1);
        record_range(w0, w1, cfg, r0, r1);

        Timings t;
        MPI_Barrier(MPI_COMM_WORLD);
        double t0 = MPI_Wtime();

        std::vector<float> local(r1 - r0);
        if (rank == 0) {
            const std::vector<float>& x = stream.column(cfg.feature);
            for (int r = 1; r < size; r++) {
                std::size_t a0, a1, b0, b1;
                block_range(nw, size, r, a0, a1);
                record_range(a0, a1, cfg, b0, b1);
                MPI_Send(x.data() + b0, b1 - b0, MPI_FLOAT, r, 0, MPI_COMM_WORLD);
            }
            std::copy(x.begin() + r0, x.begin() + r1, local.begin());
        } else {
            MPI_Recv(local.data(), local.size(), MPI_FLOAT, 0, 0, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
        }
        double t1 = MPI_Wtime();
        t.distribute = t1 - t0;

        long long my_nw = w1 - w0;
        std::vector<std::uint32_t> counts(my_nw * B);
        #pragma omp parallel for schedule(static)
        for (long long w = 0; w < my_nw; w++)
            histogram(&local[w * cfg.step], cfg.window, cfg.bins, &counts[w * B]);
        double t2 = MPI_Wtime();

        std::vector<double> my_dist(my_nw);
        #pragma omp parallel for schedule(static)
        for (long long w = 0; w < my_nw; w++)
            my_dist[w] = l1_distance(&counts[w * B], cfg.window, ref.data(), B);
        double t3 = MPI_Wtime();

        std::vector<int> recv_counts(size), displs(size);
        for (int r = 0; r < size; r++) {
            std::size_t a0, a1;
            block_range(nw, size, r, a0, a1);
            recv_counts[r] = a1 - a0;
            displs[r] = a0;
        }
        std::vector<double> dist(rank == 0 ? nw : 0);
        MPI_Gatherv(my_dist.data(), my_nw, MPI_DOUBLE, dist.data(), recv_counts.data(), displs.data(),
                    MPI_DOUBLE, 0, MPI_COMM_WORLD);
        t.collect = MPI_Wtime() - t3;

        double hist_time = t2 - t1, cmp_time = t3 - t2;
        MPI_Reduce(&hist_time, &t.histogram, 1, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);
        MPI_Reduce(&cmp_time, &t.compare, 1, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);

        if (rank == 0) {
            auto results = make_results(dist, stream, cfg);
            write_results(cfg.output_path, results);
#ifdef _OPENMP
            if (omp_get_max_threads() > 1)
                std::printf("[mpi] %d threads per rank\n", omp_get_max_threads());
#endif
            report("mpi", size, cfg, n, results, t);
        }
    } catch (const std::exception& e) {
        std::fprintf(stderr, "rank %d: %s\n", rank, e.what());
        MPI_Abort(MPI_COMM_WORLD, 1);
    }

    MPI_Finalize();
    return 0;
}
