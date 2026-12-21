// P1-19: best combined Problem 1 kernel. All rows search 2^31 candidates with 7 fixed low bits
// (P1-01 at chunk (12,-40)) and must find planted world seed 123456789012.
//   nvcc -O3 -arch=sm_75 -o combo combo.cu && ./combo
#include <cstdio>
#include <cstdlib>
#include <cuda_runtime.h>
#include "p1_core.cuh"

#define HIT(s) do { unsigned long long idx = atomicAdd(count, 1ULL); if (idx < 64) out[idx] = (s); } while (0)

// A: grid-stride (current bench.cu kernel)
__global__ void kA(uint64_t D, int64_t cx, int64_t cz, int k, uint64_t low, uint64_t n, unsigned long long *count, uint64_t *out) {
    for (uint64_t i = blockIdx.x * (uint64_t)blockDim.x + threadIdx.x; i < n; i += (uint64_t)gridDim.x * blockDim.x) {
        uint64_t s = (i << k) | low;
        if (passes_filter(s, D, cx, cz) && decoration(s, cx, cz) == D) HIT(s);
    }
}
// B: P1-05 runs of 256 consecutive candidates per thread
__global__ void kB(uint64_t D, int64_t cx, int64_t cz, int k, uint64_t low, uint64_t nruns, unsigned long long *count, uint64_t *out) {
    for (uint64_t r = blockIdx.x * (uint64_t)blockDim.x + threadIdx.x; r < nruns; r += (uint64_t)gridDim.x * blockDim.x) {
        uint64_t s = ((r * 256) << k) | low, inc = 1ULL << k;
        #pragma unroll 4
        for (uint32_t j = 0; j < 256; j++, s += inc)
            if (passes_filter(s, D, cx, cz) && decoration(s, cx, cz) == D) HIT(s);
    }
}
// T: P1-04 as in bench.cu
__global__ void kT(uint64_t D, int64_t cx, int64_t cz, int k, uint64_t low, uint64_t unit0, uint64_t nthreads, unsigned long long *count, uint64_t *out) {
    const uint64_t step = TW_MA << TW_WLO;
    for (uint64_t i = blockIdx.x * (uint64_t)blockDim.x + threadIdx.x; i < nthreads; i += (uint64_t)gridDim.x * blockDim.x) {
        uint64_t unit = unit0 + i / 256, j = (i % 256) * 256;
        tw_unit u = tw_setup(unit, k, low);
        uint64_t w = u.W0 + j * step;
        for (int r = 0; r < 256; r++, j++, w += step) {
            uint64_t lo, s = tw_candidate(u, j, w, lo);
            if (passes_filter_lo(s, lo, D, cx, cz) && decoration(s, cx, cz) == D) HIT(s);
        }
    }
}
// L: P1-04 lean (P1-19 candidate): 32-bit window updates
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

static unsigned long long *dc; static uint64_t *dout;
static const uint64_t PLANTED = 123456789012ULL;

template <class F> static float row(const char *name, uint64_t n, F launch, float ref) {
    float best = 1e30f; unsigned long long cnt = 0; uint64_t found[64]; int ok = 0;
    for (int rep = 0; rep < 7; rep++) {
        cudaMemset(dc, 0, sizeof *dc);
        cudaEvent_t a, b; cudaEventCreate(&a); cudaEventCreate(&b);
        cudaEventRecord(a); launch(); cudaEventRecord(b); cudaEventSynchronize(b);
        float ms; cudaEventElapsedTime(&ms, a, b); if (ms < best) best = ms;
        cudaError_t e = cudaGetLastError(); if (e != cudaSuccess) { printf("CUDA error: %s\n", cudaGetErrorString(e)); exit(1); }
    }
    cudaMemcpy(&cnt, dc, sizeof cnt, cudaMemcpyDeviceToHost);
    cudaMemcpy(found, dout, sizeof found, cudaMemcpyDeviceToHost);
    for (unsigned long long i = 0; i < cnt && i < 64; i++) ok |= found[i] == PLANTED;
    printf("%-36s %7.1f ms  %6.2f G/s  %5.3fx  %s\n", name, best, n / best / 1e6, ref > 0 ? ref / best : 1.0,
           ok ? "found" : "NOT FOUND (invalid)");
    return best;
}

int main() {
    uint64_t D = (uint64_t)4636992253327098452LL; int64_t cx = 12, cz = -40;
    uint64_t low; int k = coord_bits(D, cx, cz, &low);
    uint64_t n = 1ULL << (38 - k), nunits = n >> TW_WIN, pu = tw_locate(PLANTED, k), unit0 = pu - nunits / 2;
    cudaMalloc(&dc, sizeof *dc); cudaMalloc(&dout, 64 * sizeof *dout);
    cudaDeviceProp p; cudaGetDeviceProperties(&p, 0); int sms = p.multiProcessorCount;
    printf("GPU: %s, %d SMs, %d fixed bits, 2^%d candidates per row. Speedups are vs the first row.\n\n", p.name, sms, k, 38 - k);
    float ref = row("A grid-stride        8 blk/SM x 512", n, [&] { kA<<<sms * 8, 512>>>(D, cx, cz, k, low, n, dc, dout); }, 0);
    row("B runs (P1-05)       8 blk/SM x 256", n, [&] { kB<<<sms * 8, 256>>>(D, cx, cz, k, low, n / 256, dc, dout); }, ref);
    row("T top-window (P1-04) 8 blk/SM x 256", n, [&] { kT<<<sms * 8, 256>>>(D, cx, cz, k, low, unit0, n / 256, dc, dout); }, ref);
    row("L lean top-window    8 blk/SM x 256", n, [&] { kL<<<sms * 8, 256>>>(D, cx, cz, k, low, unit0, n / 256, dc, dout); }, ref);
    row("L lean top-window    8 blk/SM x 512", n, [&] { kL<<<sms * 8, 512>>>(D, cx, cz, k, low, unit0, n / 256, dc, dout); }, ref);
    row("A grid-stride (repeat, drift check)", n, [&] { kA<<<sms * 8, 512>>>(D, cx, cz, k, low, n, dc, dout); }, ref);
    return 0;
}
