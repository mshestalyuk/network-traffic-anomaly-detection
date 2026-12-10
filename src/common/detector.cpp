#include "tcd/detector.hpp"

#include <cmath>
#include <stdexcept>

namespace tcd {

const char* to_string(Feature f) {
    return f == Feature::Length ? "length" : "iat";
}

void histogram(const float* x, std::size_t n, const BinSpec& bs, std::uint32_t* out) {
    float sc = bs.scale();
    std::fill(out, out + bs.bins, 0);
    for (std::size_t i = 0; i < n; i++)
        out[bs.index(x[i], sc)]++;
}

std::vector<double> reference_profile(const std::vector<float>& x, const BinSpec& bs) {
    if (x.empty())
        throw std::runtime_error("reference is empty");
    std::vector<std::uint32_t> counts(bs.bins);
    histogram(x.data(), x.size(), bs, counts.data());

    std::vector<double> ref(bs.bins);
    for (int b = 0; b < bs.bins; b++)
        ref[b] = counts[b] * (1.0 / x.size());
    return ref;
}

double l1_distance(const std::uint32_t* counts, std::size_t n, const double* ref, int bins) {
    double inv = 1.0 / n;
    double sum = 0.0;
    for (int b = 0; b < bins; b++)
        sum += std::fabs(counts[b] * inv - ref[b]);
    return sum;
}

std::vector<WindowResult> make_results(const std::vector<double>& dist, const Stream& stream, const Config& cfg) {
    std::vector<WindowResult> res(dist.size());
    for (std::size_t w = 0; w < dist.size(); w++) {
        std::size_t first = w * cfg.step;
        std::size_t last = first + cfg.window - 1;
        res[w] = {w, first, last, stream.timestamp[first], stream.timestamp[last], dist[w], dist[w] > cfg.threshold};
    }
    return res;
}

}
