// Problem 1 GPU benchmark: baseline (5 fixed low bits) vs coordinate bits (P1-01), same seed range.
// Our own implementation of the bounty's baseline strategy; written for this repo.
//
//   nvcc -O3 -arch=native -o bench bench.cu      (older nvcc: -arch=sm_75 for T4, sm_89 for RTX 4090)
//   ./bench [log2_seed_range] [decorationSeed chunkX chunkZ]
//
// Default: planted world seed 123456789012 at chunk (12,-40), searching world seeds [0, 2^38).
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <cuda_runtime.h>
#include "p1_core.cuh"

// Candidate i is world seed (i << k) | low. Grid-stride loop over n candidates.
__global__ void search(uint64_t D, int64_t cx, int64_t cz, int k, uint64_t low, uint64_t n,
                       unsigned long long *count, uint64_t *out) {
    for (uint64_t i = blockIdx.x * (uint64_t)blockDim.x + threadIdx.x; i < n; i += (uint64_t)gridDim.x * blockDim.x) {
        uint64_t s = (i << k) | low;
        if (!passes_filter(s, D, cx, cz)) continue;
        if (decoration(s, cx, cz) != D) continue;
        unsigned long long idx = atomicAdd(count, 1ULL);
        if (idx < 64) out[idx] = s;
    }
}

static double run(const char *name, uint64_t D, int64_t cx, int64_t cz, int k, uint64_t low, int range_bits) {
    uint64_t n = range_bits > k ? (1ULL << (range_bits - k)) : 1;
    unsigned long long *dcount; uint64_t *dout;
    cudaMalloc(&dcount, sizeof *dcount); cudaMalloc(&dout, 64 * sizeof *dout);
    int sms; cudaDeviceGetAttribute(&sms, cudaDevAttrMultiProcessorCount, 0);
    double best = 1e30; unsigned long long cnt = 0; uint64_t found[64];
    for (int rep = 0; rep < 3; rep++) {                       // best of 3
        cudaMemset(dcount, 0, sizeof *dcount);
        cudaEvent_t a, b; cudaEventCreate(&a); cudaEventCreate(&b);
        cudaEventRecord(a);
        search<<<sms * 8, 256>>>(D, cx, cz, k, low, n, dcount, dout);
        cudaEventRecord(b); cudaEventSynchronize(b);
        float ms; cudaEventElapsedTime(&ms, a, b);
        if (ms < best) best = ms;
        cudaError_t e = cudaGetLastError();
        if (e != cudaSuccess) { printf("CUDA error: %s\n", cudaGetErrorString(e)); exit(1); }
    }
    cudaMemcpy(&cnt, dcount, sizeof cnt, cudaMemcpyDeviceToHost);
    cudaMemcpy(found, dout, 64 * sizeof *dout, cudaMemcpyDeviceToHost);
    printf("%-28s fixed bits %2d  candidates 2^%-2d  %9.1f ms  %.2f G candidates/s  found:",
           name, k, range_bits - k, best, n / best / 1e6);
    for (unsigned long long i = 0; i < cnt && i < 64; i++) printf(" %llu", (unsigned long long)found[i]);
    printf("\n");
    cudaFree(dcount); cudaFree(dout);
    return best;
}

int main(int argc, char **argv) {
    int range_bits = argc > 1 ? atoi(argv[1]) : 38;
    // Default test case: world seed 123456789012 (< 2^37) at chunk (12, -40); both searches must find it.
    uint64_t D = (uint64_t)4636992253327098452LL; int64_t cx = 12, cz = -40;
    if (argc > 4) { D = (uint64_t)strtoll(argv[2], 0, 0); cx = atoll(argv[3]); cz = atoll(argv[4]); }
    cudaDeviceProp p; cudaGetDeviceProperties(&p, 0);
    printf("GPU: %s, %d SMs. Searching world seeds [0, 2^%d) for decoration seed %llu at chunk (%lld, %lld)\n",
           p.name, p.multiProcessorCount, range_bits, (unsigned long long)D, (long long)cx, (long long)cz);

    double tb = run("baseline (5 bits)", D, cx, cz, 5, baseline_low(D, cx, cz), range_bits);

    uint64_t low; int k = coord_bits(D, cx, cz, &low);
    if (k == 0) { printf("chunk (0,0): decoration seed == world seed, nothing to search\n"); return 0; }
    if (k <= 5) { printf("odd chunk coordinate: coordinate bits give nothing extra here (same 5 bits)\n"); return 0; }
    double tc = run("coordinate bits (P1-01)", D, cx, cz, k, low, range_bits);
    printf("\nSpeedup: %.2fx (expected about %llux for this chunk)\n", tb / tc, 1ULL << (k - 5));
    return 0;
}
