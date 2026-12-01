#pragma once

#include "tcd/types.hpp"

namespace tcd {

Stream load_stream(const std::string& path);
void write_results(const std::string& path, const std::vector<WindowResult>& results);

}
