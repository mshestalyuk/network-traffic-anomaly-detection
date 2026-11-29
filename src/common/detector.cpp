#include "tcd/detector.hpp"

#include <cmath>
#include <stdexcept>

namespace tcd {

const char* to_string(Feature f) { return f == Feature::Length ? "length" : "iat"; }

void histogram(const float* x, std::size_t n, const BinSpec& bs, std::uint32_t* out) {
    const float sc = bs.scale();
    for (int b = 0; b < bs.bins; ++b) out[b] = 0;
    for (std::size_t i = 0; i < n; ++i) ++out[bs.index(x[i], sc)];
}

std::vector<double> reference_profile(const std::vector<float>& x, const BinSpec& bs) {
    if (x.empty()) throw std::runtime_error("reference fragment is empty");
    std::vector<std::uint32_t> counts(bs.bins);
    histogram(x.data(), x.size(), bs, counts.data());
    std::vector<double> ref(bs.bins);
    const double inv = 1.0 / static_cast<double>(x.size());
    for (int b = 0; b < bs.bins; ++b) ref[b] = counts[b] * inv;
    return ref;
}

double l1_distance(const std::uint32_t* counts, std::size_t n, const double* ref, int bins) {
    const double inv = 1.0 / static_cast<double>(n);
    double s = 0.0;
    for (int b = 0; b < bins; ++b) s += std::fabs(counts[b] * inv - ref[b]);
    return s;
}

std::vector<WindowResult> make_results(const std::vector<double>& distances,
                                       const Stream& stream, const Config& cfg) {
    std::vector<WindowResult> out(distances.size());
    for (std::size_t w = 0; w < distances.size(); ++w) {
        const std::size_t first = w * cfg.step;
        const std::size_t last  = first + cfg.window - 1;
        out[w] = {w, first, last, stream.timestamp[first], stream.timestamp[last],
                  distances[w], distances[w] > cfg.threshold};
    }
    return out;
}

}  // namespace tcd
