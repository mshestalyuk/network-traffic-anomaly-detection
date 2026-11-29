#include "tcd/cli.hpp"

#include <cstdio>
#include <stdexcept>
#include <string>

namespace tcd {

void print_usage(const char* prog) {
    std::printf(
        "Usage: %s --stream FILE --reference FILE [options]\n"
        "\n"
        "  --stream FILE        ordered records (CSV: timestamp,length,iat)\n"
        "  --reference FILE     stable fragment used to build the reference profile\n"
        "  --out FILE           per-window results CSV          [results/out.csv]\n"
        "  --feature NAME       length | iat                    [length]\n"
        "  --window N           records per window              [1000]\n"
        "  --step N             window step (N < window => sliding) [= window]\n"
        "  --bins N             histogram bins                  [32]\n"
        "  --lo X --hi X        bin range; outside values are clamped\n"
        "                       [length: 0..1600, iat: 0..1 ms]\n"
        "  --threshold X        alarm if L1 distance > X (0..2) [0.3]\n"
        "  --bench-csv FILE     append timing row to FILE\n"
        "  -h, --help           show this help\n",
        prog);
}

bool parse_args(int argc, char** argv, Config& cfg) {
    bool lo_set = false, hi_set = false;

    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        auto val = [&]() -> std::string {
            if (i + 1 >= argc) throw std::invalid_argument("missing value for " + a);
            return argv[++i];
        };

        if (a == "-h" || a == "--help") { print_usage(argv[0]); return false; }
        else if (a == "--stream")    cfg.stream_path    = val();
        else if (a == "--reference") cfg.reference_path = val();
        else if (a == "--out")       cfg.output_path    = val();
        else if (a == "--bench-csv") cfg.bench_csv      = val();
        else if (a == "--window")    cfg.window         = std::stoul(val());
        else if (a == "--step")      cfg.step           = std::stoul(val());
        else if (a == "--bins")      cfg.bins.bins      = std::stoi(val());
        else if (a == "--lo")        { cfg.bins.lo = std::stof(val()); lo_set = true; }
        else if (a == "--hi")        { cfg.bins.hi = std::stof(val()); hi_set = true; }
        else if (a == "--threshold") cfg.threshold      = std::stod(val());
        else if (a == "--feature") {
            const std::string f = val();
            if (f == "length")   cfg.feature = Feature::Length;
            else if (f == "iat") cfg.feature = Feature::Iat;
            else throw std::invalid_argument("unknown feature: " + f);
        } else {
            throw std::invalid_argument("unknown option: " + a);
        }
    }

    if (cfg.feature == Feature::Iat) {   // feature-specific default range
        if (!lo_set) cfg.bins.lo = 0.0f;
        if (!hi_set) cfg.bins.hi = 1.0f;
    }
    if (cfg.step == 0) cfg.step = cfg.window;

    if (cfg.stream_path.empty() || cfg.reference_path.empty())
        throw std::invalid_argument("--stream and --reference are required");
    if (cfg.window == 0)              throw std::invalid_argument("--window must be > 0");
    if (cfg.step > cfg.window)        throw std::invalid_argument("--step must be <= --window");
    if (cfg.bins.bins <= 0)           throw std::invalid_argument("--bins must be > 0");
    if (!(cfg.bins.hi > cfg.bins.lo)) throw std::invalid_argument("--hi must be > --lo");
    return true;
}

}  // namespace tcd
