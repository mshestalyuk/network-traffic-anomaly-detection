#pragma once

#include "tcd/types.hpp"

namespace tcd {

// Parses the command line shared by all versions. Throws std::invalid_argument
// on bad input; returns false if --help was printed.
bool parse_args(int argc, char** argv, Config& cfg);

void print_usage(const char* prog);

}  // namespace tcd
