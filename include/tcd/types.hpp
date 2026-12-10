#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace tcd {

enum class Feature { Length, Iat };

const char* to_string(Feature f);

struct Stream {
    std::vector<double> timestamp;  // s
    std::vector<float> length;      // bytes
    std::vector<float> iat;         // ms

    std::size_t size() const { return timestamp.size(); }
    const std::vector<float>& column(Feature f) const { return f == Feature::Length ? length : iat; }
};

// values outside [lo, hi) go to the first/last bin
struct BinSpec {
    float lo = 0.0f;
    float hi = 1600.0f;
    int bins = 32;

    float scale() const { return bins / (hi - lo); }

    int index(float v, float sc) const {
        int b = static_cast<int>((v - lo) * sc);
        return std::clamp(b, 0, bins - 1);
    }
};

struct Config {
    std::string stream_path;
    std::string reference_path;
    std::string output_path = "results/out.csv";
    std::string bench_csv;

    Feature feature = Feature::Length;
    std::size_t window = 1000;
    std::size_t step = 0;  // 0 = same as window
    BinSpec bins;
    double threshold = 0.3;
};

struct WindowResult {
    std::size_t index;
    std::size_t first_record;
    std::size_t last_record;
    double t_start;
    double t_end;
    double distance;
    bool alarm;
};

struct Timings {
    double distribute = 0;
    double histogram = 0;
    double compare = 0;
    double collect = 0;

    double total() const { return distribute + histogram + compare + collect; }
};

}
