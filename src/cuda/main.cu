// CUDA version: kernel 1 builds per-window histograms in shared memory,
// kernel 2 computes the L1 distance to the reference profile.
// Both stages (and the transfers) are timed separately with CUDA events.

#include <cuda_runtime.h>

#include <cstdio>
#include <cstdlib>
#include <exception>
#include <initializer_list>

#include "tcd/cli.hpp"
#include "tcd/detector.hpp"
#include "tcd/io.hpp"
#include "tcd/report.hpp"

using namespace tcd;

#define CUDA_CHECK(call)                                                              \
    do {                                                                              \
        cudaError_t err_ = (call);                                                    \
        if (err_ != cudaSuccess) {                                                    \
            std::fprintf(stderr, "CUDA error %s at %s:%d\n", cudaGetErrorString(err_), \
                         __FILE__, __LINE__);                                         \
            std::exit(1);                                                             \
        }                                                                             \
    } while (0)

// One block per window (grid-stride if there are more windows than blocks).
__global__ void histogram_kernel(const float* x, std::size_t nw, std::size_t window,
                                 std::size_t step, BinSpec bs, std::uint32_t* counts) {
    extern __shared__ unsigned int sh[];
    const float sc = bs.scale();

    for (std::size_t w = blockIdx.x; w < nw; w += gridDim.x) {
        for (int b = threadIdx.x; b < bs.bins; b += blockDim.x) sh[b] = 0;
        __syncthreads();

        const float* xw = x + w * step;
        for (std::size_t i = threadIdx.x; i < window; i += blockDim.x)
            atomicAdd(&sh[bs.index(xw[i], sc)], 1u);
        __syncthreads();

        for (int b = threadIdx.x; b < bs.bins; b += blockDim.x) counts[w * bs.bins + b] = sh[b];
        __syncthreads();
    }
}

// One thread per window. Same summation order as the CPU l1_distance().
__global__ void l1_kernel(const std::uint32_t* counts, std::size_t nw, int bins,
                          std::size_t window, const double* ref, double* dist) {
    const std::size_t w = blockIdx.x * static_cast<std::size_t>(blockDim.x) + threadIdx.x;
    if (w >= nw) return;
    const double inv = 1.0 / static_cast<double>(window);
    double s = 0.0;
    for (int b = 0; b < bins; ++b) s += fabs(counts[w * bins + b] * inv - ref[b]);
    dist[w] = s;
}

int main(int argc, char** argv) try {
    Config cfg;
    if (!parse_args(argc, argv, cfg)) return 0;

    const Stream stream = load_stream(cfg.stream_path);
    const auto&  x      = stream.column(cfg.feature);
    const auto   ref    = reference_profile(load_stream(cfg.reference_path).column(cfg.feature), cfg.bins);

    const std::size_t n  = x.size();
    const std::size_t nw = num_windows(n, cfg.window, cfg.step);
    const int         B  = cfg.bins.bins;

    float*         d_x      = nullptr;
    double*        d_ref    = nullptr;
    std::uint32_t* d_counts = nullptr;
    double*        d_dist   = nullptr;
    CUDA_CHECK(cudaMalloc(&d_x, n * sizeof(float)));
    CUDA_CHECK(cudaMalloc(&d_ref, B * sizeof(double)));
    CUDA_CHECK(cudaMalloc(&d_counts, nw * B * sizeof(std::uint32_t)));
    CUDA_CHECK(cudaMalloc(&d_dist, nw * sizeof(double)));

    cudaEvent_t e0, e1, e2, e3, e4;
    for (cudaEvent_t* e : {&e0, &e1, &e2, &e3, &e4}) CUDA_CHECK(cudaEventCreate(e));

    const int threads = 256;
    const int hist_blocks = static_cast<int>(nw < (1u << 20) ? nw : (1u << 20));
    const int l1_blocks   = static_cast<int>((nw + threads - 1) / threads);
    std::vector<double> dist(nw);

    CUDA_CHECK(cudaEventRecord(e0));
    CUDA_CHECK(cudaMemcpy(d_x, x.data(), n * sizeof(float), cudaMemcpyHostToDevice));
    CUDA_CHECK(cudaMemcpy(d_ref, ref.data(), B * sizeof(double), cudaMemcpyHostToDevice));
    CUDA_CHECK(cudaEventRecord(e1));

    if (nw > 0)
        histogram_kernel<<<hist_blocks, threads, B * sizeof(unsigned int)>>>(
            d_x, nw, cfg.window, cfg.step, cfg.bins, d_counts);
    CUDA_CHECK(cudaGetLastError());
    CUDA_CHECK(cudaEventRecord(e2));

    if (nw > 0)
        l1_kernel<<<l1_blocks, threads>>>(d_counts, nw, B, cfg.window, d_ref, d_dist);
    CUDA_CHECK(cudaGetLastError());
    CUDA_CHECK(cudaEventRecord(e3));

    CUDA_CHECK(cudaMemcpy(dist.data(), d_dist, nw * sizeof(double), cudaMemcpyDeviceToHost));
    CUDA_CHECK(cudaEventRecord(e4));
    CUDA_CHECK(cudaEventSynchronize(e4));

    auto ms = [](cudaEvent_t a, cudaEvent_t b) {
        float v = 0;
        cudaEventElapsedTime(&v, a, b);
        return v / 1000.0;
    };
    Timings t;
    t.distribute = ms(e0, e1);
    t.histogram  = ms(e1, e2);
    t.compare    = ms(e2, e3);
    t.collect    = ms(e3, e4);

    const auto results = make_results(dist, stream, cfg);
    write_results(cfg.output_path, results);

    int dev = 0;
    cudaDeviceProp prop{};
    CUDA_CHECK(cudaGetDevice(&dev));
    CUDA_CHECK(cudaGetDeviceProperties(&prop, dev));
    std::printf("[cuda] device %d: %s\n", dev, prop.name);
    report("cuda", 1, cfg, n, results, t);

    cudaFree(d_x); cudaFree(d_ref); cudaFree(d_counts); cudaFree(d_dist);
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "error: %s\n", e.what());
    return 1;
}
