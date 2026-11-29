#pragma once
// Building blocks of the detector. Parallel versions call these per window
// so the arithmetic stays identical to the sequential reference.

#include "tcd/types.hpp"

namespace tcd {

// Number of windows of length `window` moved by `step` over n records.
inline std::size_t num_windows(std::size_t n, std::size_t window, std::size_t step) {
    return n < window ? 0 : (n - window) / step + 1;
}

// Contiguous block [first, last) of `total` items owned by `part` of `parts`.
// Used by MPI to keep windows in time order across ranks.
inline void block_range(std::size_t total, int parts, int part,
                        std::size_t& first, std::size_t& last) {
    const std::size_t base = total / parts, rem = total % parts;
    const std::size_t p = static_cast<std::size_t>(part);
    first = p * base + (p < rem ? p : rem);
    last  = first + base + (p < rem ? 1 : 0);
}

// Stage 1: histogram of x[0..n) into out[0..bins). `out` is overwritten.
void histogram(const float* x, std::size_t n, const BinSpec& bs, std::uint32_t* out);

// Normalised (sums to 1) histogram of a stable fragment = reference profile.
std::vector<double> reference_profile(const std::vector<float>& x, const BinSpec& bs);

// Stage 2: L1 distance between normalised counts (n samples) and reference.
double l1_distance(const std::uint32_t* counts, std::size_t n,
                   const double* ref, int bins);

// Turns per-window distances into results (timestamps + alarm flags).
std::vector<WindowResult> make_results(const std::vector<double>& distances,
                                       const Stream& stream, const Config& cfg);

// TODO (2-person scope): adaptive reference profile, e.g. EWMA update of
// `ref` with windows that did NOT raise an alarm, plus analysis whether the
// update masks a slow incident (gradual change).

}  // namespace tcd
