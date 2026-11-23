#pragma once
// Core types shared by every version (seq / OpenMP / MPI / CUDA).

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#if defined(__CUDACC__)
#define TCD_HD __host__ __device__
#else
#define TCD_HD
#endif

namespace tcd {

// Feature extracted from each record and histogrammed per window.
enum class Feature { Length, Iat };

const char* to_string(Feature f);

// Ordered input stream in structure-of-arrays layout (cache/GPU friendly).
// CSV columns: timestamp [s], length [B], iat [ms].
struct Stream {
    std::vector<double> timestamp;
    std::vector<float>  length;
    std::vector<float>  iat;

    std::size_t size() const { return timestamp.size(); }
    const std::vector<float>& column(Feature f) const {
        return f == Feature::Length ? length : iat;
    }
};

// Uniform bins on [lo, hi). Values outside are clamped to the edge bins.
// The SAME BinSpec (and this exact index() formula) is used by every
// version, so all implementations produce identical histograms.
struct BinSpec {
    float lo   = 0.0f;
    float hi   = 1600.0f;
    int   bins = 32;

    TCD_HD float scale() const { return static_cast<float>(bins) / (hi - lo); }

    TCD_HD int index(float v, float sc) const {
        int b = static_cast<int>((v - lo) * sc);
        if (b < 0) b = 0;
        if (b >= bins) b = bins - 1;
        return b;
    }
};

struct Config {
    std::string stream_path;
    std::string reference_path;     // separate stable fragment -> reference profile
    std::string output_path = "results/out.csv";
    std::string bench_csv;          // optional: append timing row here

    Feature     feature   = Feature::Length;
    std::size_t window    = 1000;   // records per window
    std::size_t step      = 0;      // 0 => step = window (tumbling windows)
    BinSpec     bins;
    double      threshold = 0.3;    // alarm if L1 distance > threshold (L1 in [0, 2])
};

struct WindowResult {
    std::size_t index;
    std::size_t first_record;
    std::size_t last_record;
    double      t_start;
    double      t_end;
    double      distance;
    bool        alarm;
};

// Stage timings in seconds. Not every version fills every field.
struct Timings {
    double distribute = 0;  // MPI scatter / CUDA host->device
    double histogram  = 0;  // stage 1: counting
    double compare    = 0;  // stage 2: distance to reference
    double collect    = 0;  // MPI gather / CUDA device->host
    double total() const { return distribute + histogram + compare + collect; }
};

}  // namespace tcd
