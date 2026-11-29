// OpenMP version: windows processed in parallel, each thread builds local
// histograms. The comparison stage starts only after all counting is done.

#include <omp.h>

#include <cstdio>
#include <exception>

#include "tcd/cli.hpp"
#include "tcd/detector.hpp"
#include "tcd/io.hpp"
#include "tcd/report.hpp"
#include "tcd/timer.hpp"

using namespace tcd;

int main(int argc, char** argv) try {
    Config cfg;
    if (!parse_args(argc, argv, cfg)) return 0;

    const Stream stream = load_stream(cfg.stream_path);
    const auto&  x      = stream.column(cfg.feature);
    const auto   ref    = reference_profile(load_stream(cfg.reference_path).column(cfg.feature), cfg.bins);

    const long long nw = static_cast<long long>(num_windows(x.size(), cfg.window, cfg.step));
    const int       B  = cfg.bins.bins;
    std::vector<std::uint32_t> counts(static_cast<std::size_t>(nw) * B);
    std::vector<double>        dist(nw);
    Timings t;

    // Stage 1: each window's histogram is private to the thread computing it.
    // TODO: variant 2 - parallelise *within* a window (per-thread partial
    //       histograms + reduction) and compare both strategies vs. window size.
    Timer timer;
#pragma omp parallel for schedule(static)
    for (long long w = 0; w < nw; ++w)
        histogram(x.data() + w * cfg.step, cfg.window, cfg.bins, &counts[w * B]);
    t.histogram = timer.seconds();   // implicit barrier above => counting finished

    // Stage 2
    timer.reset();
#pragma omp parallel for schedule(static)
    for (long long w = 0; w < nw; ++w)
        dist[w] = l1_distance(&counts[w * B], cfg.window, ref.data(), B);
    t.compare = timer.seconds();

    const auto results = make_results(dist, stream, cfg);
    write_results(cfg.output_path, results);
    report("omp", omp_get_max_threads(), cfg, x.size(), results, t);
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "error: %s\n", e.what());
    return 1;
}
