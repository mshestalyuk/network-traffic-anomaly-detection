#include "tcd/cli.hpp"

#include <cstdio>
#include <stdexcept>

namespace tcd {

void print_usage(const char* prog) {
    std::printf("usage: %s --stream FILE --reference FILE [options]\n\n"
                "  --out FILE         output csv (default results/out.csv)\n"
                "  --feature NAME     length or iat (default length)\n"
                "  --window N         records per window (default 1000)\n"
                "  --step N           window step (default = window)\n"
                "  --bins N           histogram bins (default 32)\n"
                "  --lo X --hi X      histogram range (default 0..1600 for length, 0..1 for iat)\n"
                "  --threshold X      alarm when L1 distance > X (default 0.3)\n"
                "  --bench-csv FILE   append timings to FILE\n",
                prog);
}

bool parse_args(int argc, char** argv, Config& cfg) {
    bool lo_set = false, hi_set = false;

    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        if (a == "-h" || a == "--help") {
            print_usage(argv[0]);
            return false;
        }
        if (i + 1 >= argc)
            throw std::invalid_argument("missing value for " + a);
        std::string v = argv[++i];

        if (a == "--stream") cfg.stream_path = v;
        else if (a == "--reference") cfg.reference_path = v;
        else if (a == "--out") cfg.output_path = v;
        else if (a == "--bench-csv") cfg.bench_csv = v;
        else if (a == "--window") cfg.window = std::stoul(v);
        else if (a == "--step") cfg.step = std::stoul(v);
        else if (a == "--bins") cfg.bins.bins = std::stoi(v);
        else if (a == "--threshold") cfg.threshold = std::stod(v);
        else if (a == "--lo") { cfg.bins.lo = std::stof(v); lo_set = true; }
        else if (a == "--hi") { cfg.bins.hi = std::stof(v); hi_set = true; }
        else if (a == "--feature") {
            if (v == "length") cfg.feature = Feature::Length;
            else if (v == "iat") cfg.feature = Feature::Iat;
            else throw std::invalid_argument("unknown feature " + v);
        } else {
            throw std::invalid_argument("unknown option " + a);
        }
    }

    if (cfg.feature == Feature::Iat) {
        if (!lo_set) cfg.bins.lo = 0.0f;
        if (!hi_set) cfg.bins.hi = 1.0f;
    }
    if (cfg.step == 0)
        cfg.step = cfg.window;

    if (cfg.stream_path.empty() || cfg.reference_path.empty())
        throw std::invalid_argument("--stream and --reference are required");
    if (cfg.window == 0 || cfg.step > cfg.window)
        throw std::invalid_argument("need window > 0 and step <= window");
    if (cfg.bins.bins <= 0 || cfg.bins.hi <= cfg.bins.lo)
        throw std::invalid_argument("bad histogram range");
    return true;
}

}
