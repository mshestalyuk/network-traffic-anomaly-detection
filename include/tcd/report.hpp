#pragma once

#include "tcd/types.hpp"

namespace tcd {

// Prints a one-line summary to stdout and, if cfg.bench_csv is set, appends
// a row to that CSV (header written when the file is new).
void report(const char* version, int workers, const Config& cfg, std::size_t records,
            const std::vector<WindowResult>& results, const Timings& t);

}  // namespace tcd
