// P1-19 end-to-end: everything together (P1-01 coordinate bits + P1-04 lean top-window + P1-05 runs)
// against the plain 5-bit baseline, for every kind of chunk, then averaged over random chunks.
//   nvcc -O3 -arch=sm_75 -o final final.cu && ./final
//
// For each chunk, both solvers search the same 2^-26 fraction of their full search space
// (baseline: world seeds [0, 2^38) with 5 fixed bits; combined: 2^(38-k) candidates with k fixed bits,
// as whole top-window blocks around the planted seed), so time ratio = full-search speedup for that chunk.
// Each must find the planted world seed 123456789012.
// Random chunks: j = min(v2(chunkX), v2(chunkZ)) has P(j) = (3/4) 4^-j, k = 5 + j fixed bits.
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <cuda_runtime.h>
#include "p1_core.cuh"

#define HIT(s) do { unsigned long long idx = atomicAdd(count, 1ULL); if (idx < 64) out[idx] = (s); } while (0)

// Baseline: plain grid-stride, 5 fixed bits (as in bench.cu)
__global__ void kBase(uint64_t D, int64_t cx, int64_t cz, int k, uint64_t low, uint64_t n, unsigned long long *count, uint64_t *out) {
    for (uint64_t i = blockIdx.x * (uint64_t)blockDim.x + threadIdx.x; i < n; i += (uint64_t)gridDim.x * blockDim.x) {
        uint64_t s = (i << k) | low;
        if (passes_filter(s, D, cx, cz) && decoration(s, cx, cz) == D) HIT(s);
    }
}
// Combined, k <= 14: lean top-window, runs of 256 per thread
__global__ void kL(uint64_t D, int64_t cx, int64_t cz, int k, uint64_t low, uint64_t unit0, uint64_t nthreads, unsigned long long *count, uint64_t *out) {
    for (uint64_t i = blockIdx.x * (uint64_t)blockDim.x + threadIdx.x; i < nthreads; i += (uint64_t)gridDim.x * blockDim.x) {
        uint64_t unit = unit0 + i / 256; uint32_t j = (uint32_t)(i % 256) * 256;
        tw2_unit u = tw2_setup(unit, k, low);
        uint32_t whi = u.whi0 + j * TW2_STEP;
        #pragma unroll 4
        for (int r = 0; r < 256; r++, j++, whi += TW2_STEP) {
            uint64_t lo, s = tw2_candidate(u, j, whi, lo);
            if (passes_filter_lo(s, lo, D, cx, cz) && decoration(s, cx, cz) == D) HIT(s);
        }
    }
}
// Combined, k > 14 (both coordinates divisible by 512, ~1 chunk in a million): P1-05 runs
__global__ void kRuns(uint64_t D, int64_t cx, int64_t cz, int k, uint64_t low, uint64_t nruns, unsigned long long *count, uint64_t *out) {
    for (uint64_t r = blockIdx.x * (uint64_t)blockDim.x + threadIdx.x; r < nruns; r += (uint64_t)gridDim.x * blockDim.x) {
        uint64_t s = ((r * 256) << k) | low, inc = 1ULL << k;
        #pragma unroll 4
        for (uint32_t j = 0; j < 256; j++, s += inc)
            if (passes_filter(s, D, cx, cz) && decoration(s, cx, cz) == D) HIT(s);
    }
}

static unsigned long long *dc; static uint64_t *dout;
static const uint64_t PLANTED = 123456789012ULL;

template <class F> static float timed(F launch, bool &found) {
    float best = 1e30f; unsigned long long cnt = 0; uint64_t f[64];
    for (int rep = 0; rep < 5; rep++) {
        cudaMemset(dc, 0, sizeof *dc);
        cudaEvent_t a, b; cudaEventCreate(&a); cudaEventCreate(&b);
        cudaEventRecord(a); launch(); cudaEventRecord(b); cudaEventSynchronize(b);
        float ms; cudaEventElapsedTime(&ms, a, b); if (ms < best) best = ms;
        cudaError_t e = cudaGetLastError(); if (e != cudaSuccess) { printf("CUDA error: %s\n", cudaGetErrorString(e)); exit(1); }
    }
    cudaMemcpy(&cnt, dc, sizeof cnt, cudaMemcpyDeviceToHost);
    cudaMemcpy(f, dout, sizeof f, cudaMemcpyDeviceToHost);
    found = false; for (unsigned long long i = 0; i < cnt && i < 64; i++) found |= f[i] == PLANTED;
    return best;
}

int main() {
    cudaMalloc(&dc, sizeof *dc); cudaMalloc(&dout, 64 * sizeof *dout);
    cudaDeviceProp p; cudaGetDeviceProperties(&p, 0); int sms = p.multiProcessorCount;
    printf("GPU: %s, %d SMs. Each row: baseline and combined solver search the same fraction (2^-26) of their space.\n\n", p.name, sms);
    printf(" j  chunk            fixed bits  baseline ms  combined ms  speedup  P(random chunk)  check\n");
    const int R = 38;
    double mean_ratio = 0, weight = 0; bool all_ok = true;
    for (int jj = 0; jj <= 10; jj++) {
        int64_t cx = 3LL << jj, cz = 5LL << (jj + 1);                 // min v2 = jj
        uint64_t D = decoration(PLANTED, cx, cz);
        bool okb, okc;
        uint64_t nb = 1ULL << (R - 5);
        float tb = timed([&] { kBase<<<sms * 8, 256>>>(D, cx, cz, 5, baseline_low(D, cx, cz), nb, dc, dout); }, okb);
        uint64_t low; int k = coord_bits(D, cx, cz, &low);
        uint64_t n = 1ULL << (R - k);
        float tc;
        if (k <= 14) {
            uint64_t nunits = n >> TW_WIN, pu = tw_locate(PLANTED, k), unit0 = pu >= nunits / 2 ? pu - nunits / 2 : 0;
            tc = timed([&] { kL<<<sms * 8, 256>>>(D, cx, cz, k, low, unit0, n / 256, dc, dout); }, okc);
        } else {
            tc = timed([&] { kRuns<<<sms * 8, 256>>>(D, cx, cz, k, low, n / 256 ? n / 256 : 1, dc, dout); }, okc);
        }
        double P = jj < 10 ? 0.75 * pow(4.0, -jj) : pow(4.0, -10);   // last row stands for all j >= 10
        mean_ratio += P * (tc / tb); weight += P;
        all_ok &= okb && okc;
        printf("%2d  (%6lld,%6lld)  %2d          %9.2f    %9.3f   %7.2fx  %.6f         %s\n", jj, (long long)cx, (long long)cz, k, tb, tc, tb / tc, P,
               okb && okc ? "found" : "NOT FOUND (invalid)");
    }
    double avg = weight / mean_ratio;
    printf("\nAverage over random chunks (expected runtime): %.3fx faster than the baseline, score %.3f (baseline 59)\n", avg, 59 - log2(avg));
    printf("For comparison, coordinate bits alone would give exactly 7/6 = 1.167x on random chunks.\n");
    printf(all_ok ? "All rows found the planted seed.\n" : "SOME ROWS FAILED: result invalid.\n");
    return 0;
}
