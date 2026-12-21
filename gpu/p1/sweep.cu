// P1-05 test: is the P1-01 kernel compute-bound, or does launch shape / loop structure matter?
//   nvcc -O3 -arch=sm_75 -o sweep sweep.cu && ./sweep
// Every row searches the same 2^31 candidates (planted world seed 123456789012 at chunk (12,-40))
// and must find the seed. If all rows are within a few %, the kernel is compute-bound and
// launch tuning can't help; only cutting instructions per candidate can.
#include <cstdio>
#include <cstdlib>
#include <cuda_runtime.h>
#include "p1_core.cuh"

// A: grid-stride, 64-bit index (same as bench.cu)
__global__ void kA(uint64_t D, int64_t cx, int64_t cz, int k, uint64_t low, uint64_t n,
                   unsigned long long *count, uint64_t *out) {
    for (uint64_t i = blockIdx.x * (uint64_t)blockDim.x + threadIdx.x; i < n; i += (uint64_t)gridDim.x * blockDim.x) {
        uint64_t s = (i << k) | low;
        if (!passes_filter(s, D, cx, cz) || decoration(s, cx, cz) != D) continue;
        unsigned long long idx = atomicAdd(count, 1ULL); if (idx < 64) out[idx] = s;
    }
}
// B: each thread walks RUN consecutive candidates; seed advanced by one add, 32-bit loop counter
template <int RUN>
__global__ void kB(uint64_t D, int64_t cx, int64_t cz, int k, uint64_t low, uint64_t nruns,
                   unsigned long long *count, uint64_t *out) {
    for (uint64_t r = blockIdx.x * (uint64_t)blockDim.x + threadIdx.x; r < nruns; r += (uint64_t)gridDim.x * blockDim.x) {
        uint64_t s = ((r * RUN) << k) | low, inc = 1ULL << k;
        #pragma unroll 4
        for (uint32_t j = 0; j < RUN; j++, s += inc) {
            if (!passes_filter(s, D, cx, cz) || decoration(s, cx, cz) != D) continue;
            unsigned long long idx = atomicAdd(count, 1ULL); if (idx < 64) out[idx] = s;
        }
    }
}

static unsigned long long *dc; static uint64_t *dout;
static const uint64_t PLANTED = 123456789012ULL;

template <class F> static void row(const char *name, uint64_t n, F launch) {
    float best = 1e30f; unsigned long long cnt = 0; uint64_t found[64]; int ok = 0;
    for (int rep = 0; rep < 5; rep++) {
        cudaMemset(dc, 0, sizeof *dc);
        cudaEvent_t a, b; cudaEventCreate(&a); cudaEventCreate(&b);
        cudaEventRecord(a); launch(); cudaEventRecord(b); cudaEventSynchronize(b);
        float ms; cudaEventElapsedTime(&ms, a, b); if (ms < best) best = ms;
        cudaError_t e = cudaGetLastError(); if (e != cudaSuccess) { printf("CUDA error: %s\n", cudaGetErrorString(e)); exit(1); }
    }
    cudaMemcpy(&cnt, dc, sizeof cnt, cudaMemcpyDeviceToHost);
    cudaMemcpy(found, dout, sizeof found, cudaMemcpyDeviceToHost);
    for (unsigned long long i = 0; i < cnt && i < 64; i++) ok |= found[i] == PLANTED;
    printf("%-34s %8.1f ms  %6.2f G/s  %s\n", name, best, n / best / 1e6, ok ? "found" : "NOT FOUND (invalid)");
}

int main() {
    uint64_t D = (uint64_t)4636992253327098452LL; int64_t cx = 12, cz = -40;
    uint64_t low; int k = coord_bits(D, cx, cz, &low);
    uint64_t n = 1ULL << (38 - k);
    cudaMalloc(&dc, sizeof *dc); cudaMalloc(&dout, 64 * sizeof *dout);
    cudaDeviceProp p; cudaGetDeviceProperties(&p, 0); int sms = p.multiProcessorCount;
    printf("GPU: %s, %d SMs, %d fixed bits, 2^%d candidates per row\n\n", p.name, sms, k, 38 - k);
    char nm[64];
    for (int bpm : {2, 8, 32}) for (int thr : {128, 256, 512}) {
        snprintf(nm, sizeof nm, "A grid-stride  %2d blk/SM x %3d", bpm, thr);
        row(nm, n, [&] { kA<<<sms * bpm, thr>>>(D, cx, cz, k, low, n, dc, dout); });
    }
    snprintf(nm, sizeof nm, "B runs of 64   8 blk/SM x 256");
    row(nm, n, [&] { kB<64><<<sms * 8, 256>>>(D, cx, cz, k, low, n / 64, dc, dout); });
    snprintf(nm, sizeof nm, "B runs of 256  8 blk/SM x 256");
    row(nm, n, [&] { kB<256><<<sms * 8, 256>>>(D, cx, cz, k, low, n / 256, dc, dout); });
    snprintf(nm, sizeof nm, "B runs of 256  full occupancy");
    row(nm, n, [&] { kB<256><<<sms * (p.maxThreadsPerMultiProcessor / 256), 256>>>(D, cx, cz, k, low, n / 256, dc, dout); });
    return 0;
}
