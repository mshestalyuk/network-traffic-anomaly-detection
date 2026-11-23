#include "tcd/report.hpp"

#include <cstdio>
#include <fstream>

namespace tcd {

void report(const char* version, int workers, const Config& cfg, std::size_t records,
            const std::vector<WindowResult>& results, const Timings& t) {
    std::size_t alarms = 0;
    for (const auto& r : results) alarms += r.alarm;

    const double compute = t.histogram + t.compare;
    const double rps     = compute > 0 ? records / compute : 0.0;

    std::printf("[%s] workers=%d records=%zu windows=%zu alarms=%zu | "
                "distribute=%.4fs hist=%.4fs compare=%.4fs collect=%.4fs total=%.4fs | "
                "%.3e records/s\n",
                version, workers, records, results.size(), alarms, t.distribute, t.histogram,
                t.compare, t.collect, t.total(), rps);

    if (cfg.bench_csv.empty()) return;

    const bool is_new = !std::ifstream(cfg.bench_csv).good();
    std::FILE* f = std::fopen(cfg.bench_csv.c_str(), "a");
    if (!f) { std::perror(cfg.bench_csv.c_str()); return; }
    if (is_new)
        std::fprintf(f, "version,workers,feature,records,window,step,bins,windows,alarms,"
                        "t_distribute,t_hist,t_compare,t_collect,t_total,records_per_s\n");
    std::fprintf(f, "%s,%d,%s,%zu,%zu,%zu,%d,%zu,%zu,%.6f,%.6f,%.6f,%.6f,%.6f,%.1f\n", version,
                 workers, to_string(cfg.feature), records, cfg.window, cfg.step, cfg.bins.bins,
                 results.size(), alarms, t.distribute, t.histogram, t.compare, t.collect,
                 t.total(), rps);
    std::fclose(f);
}

}  // namespace tcd
