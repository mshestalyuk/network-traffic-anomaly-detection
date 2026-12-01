#include <omp.h>

#include <cstdio>
#include <exception>

#include "tcd/cli.hpp"
#include "tcd/detector.hpp"
#include "tcd/io.hpp"
#include "tcd/report.hpp"
#include "tcd/timer.hpp"

using namespace tcd;

int main(int argc, char** argv) {
    try {
        Config cfg;
        if (!parse_args(argc, argv, cfg))
            return 0;

        Stream stream = load_stream(cfg.stream_path);
        const std::vector<float>& x = stream.column(cfg.feature);
        std::vector<double> ref = reference_profile(load_stream(cfg.reference_path).column(cfg.feature), cfg.bins);

        long long nw = num_windows(x.size(), cfg.window, cfg.step);
        int B = cfg.bins.bins;
        std::vector<std::uint32_t> counts(nw * B);
        std::vector<double> dist(nw);
        Timings t;

        Timer timer;
        #pragma omp parallel for schedule(static)
        for (long long w = 0; w < nw; w++)
            histogram(&x[w * cfg.step], cfg.window, cfg.bins, &counts[w * B]);
        t.histogram = timer.seconds();

        timer.reset();
        #pragma omp parallel for schedule(static)
        for (long long w = 0; w < nw; w++)
            dist[w] = l1_distance(&counts[w * B], cfg.window, ref.data(), B);
        t.compare = timer.seconds();

        auto results = make_results(dist, stream, cfg);
        write_results(cfg.output_path, results);
        report("omp", omp_get_max_threads(), cfg, x.size(), results, t);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "error: %s\n", e.what());
        return 1;
    }
    return 0;
}
