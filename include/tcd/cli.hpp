#pragma once

#include "tcd/types.hpp"

namespace tcd {

// returns false when --help was printed, throws on invalid arguments
bool parse_args(int argc, char** argv, Config& cfg);
void print_usage(const char* prog);

}
