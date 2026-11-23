#pragma once

#include "tcd/types.hpp"

namespace tcd {

// Reads CSV with header "timestamp,length,iat". Throws std::runtime_error.
Stream load_stream(const std::string& path);

// Writes per-window results as CSV.
void write_results(const std::string& path, const std::vector<WindowResult>& results);

}  // namespace tcd
