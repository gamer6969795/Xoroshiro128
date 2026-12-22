// Weyl-order brute force for Problem 2 (one mixer call per seed), used as the speedup reference.
// Same header-free style as xsetseed_kernel.cu, so it builds with nvcc or clang++.
typedef unsigned int u;
typedef unsigned long long U;
#ifdef __CUDACC__
  #define D __device__ __forceinline__
  #define K extern "C" __global__
  #define S __shared__
  #define SYNC() __syncthreads()
  #define TID ((u)threadIdx.x)
  #define BID ((u)blockIdx.x)
  #define BDIM ((u)blockDim.x)
#else
  #define D __attribute__((device)) __attribute__((always_inline)) inline
  #define K extern "C" __attribute__((global))
  #define S __attribute__((shared))
  #define SYNC() asm volatile("bar.sync 0;" ::: "memory")
  #define TID __nvvm_read_ptx_sreg_tid_x()
  #define BID __nvvm_read_ptx_sreg_ctaid_x()
  #define BDIM __nvvm_read_ptx_sreg_ntid_x()
#endif
#define GOLD 0x9E3779B97F4A7C15ULL
#define SILV 0x6A09E667F3BCC909ULL

D u atom_add(u* p, u v) { u r; asm volatile("atom.global.add.u32 %0, [%1], %2;" : "=r"(r) : "l"(p), "r"(v) : "memory"); return r; }

D U mix(U z) {
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

// tab: 16 x 256 u32, the low 32 constraint bits for each byte of lo (0..7) and hi (8..15).
// Seeds with a 32-bit match are written out; the host checks all 64 constraints.
K void weyl_bf(U k0, U per_thread, const u* tab, u tgt, U* out, u* nout, u maxout) {
    S u T[16 * 256];
    for (u i = TID; i < 16 * 256; i += BDIM) T[i] = tab[i];
    SYNC();
    U k = k0 + (U)(BID * BDIM + TID) * per_thread;
    U x = k * GOLD, lo = mix(x);
    for (U i = 0; i < per_thread; i++) {
        U hi = mix(x + GOLD);
        u a = 0;
        #pragma unroll
        for (int b = 0; b < 8; b++)
            a ^= T[b * 256 + (u)((lo >> (8 * b)) & 255)] ^ T[(8 + b) * 256 + (u)((hi >> (8 * b)) & 255)];
        if (a == tgt) {
            u p = atom_add(nout, 1u);
            if (p < maxout) out[p] = x ^ SILV;
        }
        lo = hi; x += GOLD;
    }
}
