#pragma once

#include "tcd/types.hpp"

namespace tcd {

inline std::size_t num_windows(std::size_t n, std::size_t window, std::size_t step) {
    return n < window ? 0 : (n - window) / step + 1;
}

// splits `total` items into `parts` contiguous blocks, returns [first, last) of block `part`
inline void block_range(std::size_t total, int parts, int part, std::size_t& first, std::size_t& last) {
    std::size_t base = total / parts;
    std::size_t rem = total % parts;
    std::size_t p = part;
    first = p * base + std::min(p, rem);
    last = first + base + (p < rem ? 1 : 0);
}

void histogram(const float* x, std::size_t n, const BinSpec& bs, std::uint32_t* out);
std::vector<double> reference_profile(const std::vector<float>& x, const BinSpec& bs);
double l1_distance(const std::uint32_t* counts, std::size_t n, const double* ref, int bins);
std::vector<WindowResult> make_results(const std::vector<double>& dist, const Stream& stream, const Config& cfg);

// TODO: adaptive reference (EWMA over windows without alarm), check if it hides the gradual drift

}
