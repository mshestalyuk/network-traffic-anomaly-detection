#pragma once

#include "tcd/types.hpp"

namespace tcd {

void report(const char* version, int workers, const Config& cfg, std::size_t records,
            const std::vector<WindowResult>& results, const Timings& t);

}
