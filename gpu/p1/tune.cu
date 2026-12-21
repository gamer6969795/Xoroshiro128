// Tuning sweep for the combined (lean top-window) kernel: register cap, unroll depth, run length.
//   nvcc -O3 -arch=sm_75 -o tune tune.cu && ./tune
// All rows: 2^31 candidates, 7 fixed bits (chunk (12,-40)), must find planted seed 123456789012.
#include <cstdio>
#include <cstdlib>
#include <cuda_runtime.h>
#include "p1_core.cuh"

#define HIT(s) do { unsigned long long idx = atomicAdd(count, 1ULL); if (idx < 64) out[idx] = (s); } while (0)

template <int RUN, int UNROLL, int THR, int MINB>
__global__ void __launch_bounds__(THR, MINB)
kL(uint64_t D, int64_t cx, int64_t cz, int k, uint64_t low, uint64_t unit0, uint64_t nthreads, unsigned long long *count, uint64_t *out) {
    constexpr uint64_t PER_UNIT = (1u << TW_WIN) / RUN;
    for (uint64_t i = blockIdx.x * (uint64_t)blockDim.x + threadIdx.x; i < nthreads; i += (uint64_t)gridDim.x * blockDim.x) {
        uint64_t unit = unit0 + i / PER_UNIT; uint32_t j = (uint32_t)(i % PER_UNIT) * RUN;
        tw2_unit u = tw2_setup(unit, k, low);
        uint32_t whi = u.whi0 + j * TW2_STEP;
        #pragma unroll UNROLL
        for (int r = 0; r < RUN; r++, j++, whi += TW2_STEP) {
            uint64_t lo, s = tw2_candidate(u, j, whi, lo);
            if (passes_filter_lo(s, lo, D, cx, cz) && decoration(s, cx, cz) == D) HIT(s);
        }
    }
}

static unsigned long long *dc; static uint64_t *dout;
static const uint64_t PLANTED = 123456789012ULL;
static float REF = 0;

template <int RUN, int UNROLL, int THR, int MINB>
static void row(const char *name, uint64_t D, int64_t cx, int64_t cz, int k, uint64_t low, uint64_t unit0, uint64_t n, int sms, int bpm) {
    float best = 1e30f; unsigned long long cnt = 0; uint64_t f[64]; bool ok = false;
    for (int rep = 0; rep < 7; rep++) {
        cudaMemset(dc, 0, sizeof *dc);
        cudaEvent_t a, b; cudaEventCreate(&a); cudaEventCreate(&b);
        cudaEventRecord(a);
        kL<RUN, UNROLL, THR, MINB><<<sms * bpm, THR>>>(D, cx, cz, k, low, unit0, n / RUN, dc, dout);
        cudaEventRecord(b); cudaEventSynchronize(b);
        float ms; cudaEventElapsedTime(&ms, a, b); if (ms < best) best = ms;
        cudaError_t e = cudaGetLastError(); if (e != cudaSuccess) { printf("%s: CUDA error %s\n", name, cudaGetErrorString(e)); return; }
    }
    cudaMemcpy(&cnt, dc, sizeof cnt, cudaMemcpyDeviceToHost);
    cudaMemcpy(f, dout, sizeof f, cudaMemcpyDeviceToHost);
    for (unsigned long long i = 0; i < cnt && i < 64; i++) ok |= f[i] == PLANTED;
    cudaFuncAttributes at; cudaFuncGetAttributes(&at, kL<RUN, UNROLL, THR, MINB>);
    if (REF == 0) REF = best;
    printf("%-40s %3d regs  %7.1f ms  %6.2f G/s  %5.3fx  %s\n", name, at.numRegs, best, n / best / 1e6, REF / best, ok ? "found" : "NOT FOUND (invalid)");
}

int main() {
    uint64_t D = (uint64_t)4636992253327098452LL; int64_t cx = 12, cz = -40;
    uint64_t low; int k = coord_bits(D, cx, cz, &low);
    uint64_t n = 1ULL << (38 - k), nunits = n >> TW_WIN, unit0 = tw_locate(PLANTED, k) - nunits / 2;
    cudaMalloc(&dc, sizeof *dc); cudaMalloc(&dout, 64 * sizeof *dout);
    cudaDeviceProp p; cudaGetDeviceProperties(&p, 0); int s = p.multiProcessorCount;
    printf("GPU: %s, %d SMs. Speedups vs the first row (the current combined kernel).\n\n", p.name, s);
    row<256, 4, 256, 1>("current: run 256, unroll 4, 256 thr", D, cx, cz, k, low, unit0, n, s, 8);
    row<256, 4, 256, 4>("cap 64 regs (4 blocks/SM)", D, cx, cz, k, low, unit0, n, s, 8);
    row<256, 1, 256, 1>("unroll 1", D, cx, cz, k, low, unit0, n, s, 8);
    row<256, 2, 256, 1>("unroll 2", D, cx, cz, k, low, unit0, n, s, 8);
    row<256, 8, 256, 1>("unroll 8", D, cx, cz, k, low, unit0, n, s, 8);
    row<64, 4, 256, 1>("run 64", D, cx, cz, k, low, unit0, n, s, 8);
    row<1024, 4, 256, 1>("run 1024", D, cx, cz, k, low, unit0, n, s, 8);
    row<256, 4, 128, 1>("128 threads", D, cx, cz, k, low, unit0, n, s, 16);
    row<256, 4, 512, 1>("512 threads", D, cx, cz, k, low, unit0, n, s, 4);
    row<256, 2, 256, 4>("cap 64 regs + unroll 2", D, cx, cz, k, low, unit0, n, s, 8);
    row<256, 4, 256, 1>("current again (drift check)", D, cx, cz, k, low, unit0, n, s, 8);
    return 0;
}
