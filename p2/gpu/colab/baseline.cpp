// Host for baseline_kernel.cu: ./baseline <instance.txt> <log2 seeds> [ptx]
// Prints GSPS and every seed in the Weyl range [0, 2^n) that satisfies all 64 constraints.
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <chrono>
#include <vector>
#include <string>
#include <fstream>
#include <sstream>
#include "../xsetseed-research/cuda_driver.hpp"
using namespace std;
typedef uint64_t U;
typedef unsigned int u;
static U mixh(U z) { z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL; z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL; return z ^ (z >> 31); }
int main(int argc, char** argv) {
    if (argc < 3) { fprintf(stderr, "usage: %s instance.txt log2_seeds [baseline_kernel.ptx]\n", argv[0]); return 1; }
    ifstream f(argv[1]); vector<U> v; string tok;
    while (f >> tok) { if (tok[0] == '#') { getline(f, tok); continue; } v.push_back(stoull(tok, nullptr, 0)); }
    if (v.size() != 129) { fprintf(stderr, "expected 129 numbers, got %zu\n", v.size()); return 1; }
    U target = v[0]; U* rows = &v[1];
    vector<uint32_t> tab(16 * 256);
    for (int byte = 0; byte < 16; byte++) for (int x = 0; x < 256; x++) {
        U acc = 0;
        for (int t = 0; t < 8; t++) if ((x >> t) & 1) acc ^= rows[(byte < 8 ? 0 : 64) + 63 - ((byte & 7) * 8 + t)];
        tab[byte * 256 + x] = (uint32_t)acc;
    }
    int n = atoi(argv[2]);
    CudaDriver cu; if (!cu.init(getenv("CUDA_DEVICE") ? atoi(getenv("CUDA_DEVICE")) : 0)) return 1;
    CUmodule mod = cu.load_ptx(argc > 3 ? argv[3] : "baseline_kernel.ptx");
    CUfunction fn; cu.check(cu.cuModuleGetFunction(&fn, mod, "weyl_bf"), "getfn");
    const u maxout = 1u << 20;
    CUdeviceptr d_tab, d_out, d_n;
    cu.check(cu.cuMemAlloc(&d_tab, tab.size() * 4), "alloc"); cu.check(cu.cuMemcpyHtoD(d_tab, tab.data(), tab.size() * 4), "copy");
    cu.check(cu.cuMemAlloc(&d_out, maxout * 8ULL), "alloc"); cu.check(cu.cuMemAlloc(&d_n, 4), "alloc"); cu.check(cu.cuMemsetD32(d_n, 0, 1), "memset");
    const u threads = 256, blocks = (u)cu.sm_count * 8; U per = 4096;
    U per_launch = (U)threads * blocks * per, total = 1ULL << n;
    if (total % per_launch) { per = 1; while ((U)threads * blocks * per * 2 <= total && per < 4096) per *= 2; per_launch = (U)threads * blocks * per; }
    u tgt = (u)target;
    // warm-up launch (not timed)
    { U k0 = 0; void* a[] = { &k0, &per, &d_tab, &tgt, &d_out, &d_n, (void*)&maxout };
      cu.check(cu.cuLaunchKernel(fn, blocks, 1, 1, threads, 1, 1, 0, nullptr, a, nullptr), "launch"); cu.check(cu.cuCtxSynchronize(), "sync");
      cu.check(cu.cuMemsetD32(d_n, 0, 1), "memset"); }
    auto t0 = chrono::steady_clock::now();
    U done = 0;
    for (U k0 = 0; k0 < total; k0 += per_launch) {
        void* a[] = { &k0, &per, &d_tab, &tgt, &d_out, &d_n, (void*)&maxout };
        cu.check(cu.cuLaunchKernel(fn, blocks, 1, 1, threads, 1, 1, 0, nullptr, a, nullptr), "launch");
        done += per_launch;
    }
    cu.check(cu.cuCtxSynchronize(), "sync");
    double s = chrono::duration<double>(chrono::steady_clock::now() - t0).count();
    u cnt; cu.check(cu.cuMemcpyDtoH(&cnt, d_n, 4), "copy");
    vector<U> out(min(cnt, maxout)); if (!out.empty()) cu.check(cu.cuMemcpyDtoH(out.data(), d_out, out.size() * 8), "copy");
    int sols = 0;
    for (U seed : out) {
        U x = seed ^ 0x6A09E667F3BCC909ULL, lo = mixh(x), hi = mixh(x + 0x9E3779B97F4A7C15ULL), acc = 0;
        for (int j = 0; j < 64; j++) { if ((lo >> (63 - j)) & 1) acc ^= rows[j]; if ((hi >> (63 - j)) & 1) acc ^= rows[64 + j]; }
        if (acc == target) { printf("SOLUTION 0x%016llx\n", (unsigned long long)seed); sols++; }
    }
    printf("BASELINE %llu seeds in %.3f s: %.1f GSPS (32-bit matches %u, solutions %d)\n",
           (unsigned long long)done, s, done / s / 1e9, cnt, sols);
    return 0;
}
