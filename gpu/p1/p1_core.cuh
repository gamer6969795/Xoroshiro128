// Problem 1 core math, shared by bench.cu (GPU) and test_core.cpp (CPU check).
#pragma once
#include <cstdint>
#ifdef __CUDACC__
#define HD __host__ __device__ __forceinline__
#else
#define HD static inline
#endif

#define SILVER 0x6A09E667F3BCC909ULL
#define GOLDEN 0x9E3779B97F4A7C15ULL

HD uint64_t rotl(uint64_t x, int r) { return (x << r) | (x >> (64 - r)); }
HD uint64_t mix(uint64_t z) {
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}
HD uint64_t nxt(uint64_t &l, uint64_t &h) {
    uint64_t o = rotl(l + h, 17) + l, t = h ^ l;
    l = rotl(l, 49) ^ t ^ (t << 21); h = rotl(t, 28);
    return o;
}
HD int64_t nlj(uint64_t &l, uint64_t &h) {
    int32_t a = (int32_t)(nxt(l, h) >> 32), b = (int32_t)(nxt(l, h) >> 32);
    return (int64_t)((uint64_t)(int64_t)a << 32) + (int64_t)b;
}
HD uint64_t decoration(uint64_t s, int64_t cx, int64_t cz) {
    uint64_t t = s ^ SILVER, l = mix(t), h = mix(t + GOLDEN);
    uint64_t a = (uint64_t)(nlj(l, h) | 1), b = (uint64_t)(nlj(l, h) | 1);
    return ((uint64_t)(16 * cx) * a + (uint64_t)(16 * cz) * b) ^ s;
}


// Low-32-bit filter used by the kernel: true if seed s could give decoration seed D.
HD bool passes_filter(uint64_t s, uint64_t D, int64_t cx, int64_t cz) {
    uint32_t X32 = (uint32_t)(16 * cx), Z32 = (uint32_t)(16 * cz);
    uint64_t t = s ^ SILVER, l = mix(t), h = mix(t + GOLDEN);
    nxt(l, h);
    uint32_t al = (uint32_t)(nxt(l, h) >> 32) | 1;
    nxt(l, h);
    uint32_t bl = (uint32_t)(nxt(l, h) >> 32) | 1;
    return (uint32_t)(X32 * al + Z32 * bl) == (uint32_t)(D ^ s);
}

static inline int v2(int64_t x) { return x == 0 ? 99 : __builtin_ctzll((uint64_t)x); }

// Baseline: 5 low bits of the world seed are fixed by D (a, b odd and 16 | X, Z).
static inline uint64_t baseline_low(uint64_t D, int64_t cx, int64_t cz) {
    return (D ^ (uint64_t)(16 * cx + 16 * cz)) & 31;
}
// P1-01 coordinate bits: k = min(v2(16cx), v2(16cz)) + 1 low bits are fixed. Returns k (0 for chunk (0,0)).
static inline int coord_bits(uint64_t D, int64_t cx, int64_t cz, uint64_t *low) {
    int p = v2(16 * cx), q = v2(16 * cz), m = p < q ? p : q;
    if (m == 99) return 0;
    int k = m + 1 > 64 ? 64 : m + 1;
    uint64_t K = p != q ? (1ULL << m) : 0;
    *low = (D ^ K) & (k == 64 ? ~0ULL : ((1ULL << k) - 1));
    return k;
}

// ---- P1-04 top-window (port of methods/top-window/method.c) ----
// A unit is 2^16 candidates differing only in u bits 44..59, where u = t ^ (t >> 30), t = seed ^ SILVER.
// Inside a unit the lo mixer costs one add plus two small multiplies; the hi mixer is still full.
// Valid for 6 <= k <= 14 (k = number of fixed low seed bits from coord_bits).
#define TW_WIN 16
#define TW_WLO 44
#define TW_MA 0xBF58476D1CE4E5B9ULL
#define TW_MB 0x94D049BB133111EBULL

struct tw_unit { uint64_t U0, W0, c2, K; };

HD tw_unit tw_setup(uint64_t unit, int k, uint64_t low) {
    tw_unit r;
    uint64_t U0 = ((unit & ((1ULL << (TW_WLO - k)) - 1)) << k) | ((unit >> (TW_WLO - k)) << 60);
    uint64_t tlow = (low ^ SILVER) & ((1ULL << k) - 1);
    uint64_t mixlow = ((U0 >> 30) ^ (U0 >> 60)) & ((1ULL << k) - 1);
    U0 |= tlow ^ mixlow;
    uint64_t W0 = U0 * TW_MA;
    uint64_t v0 = W0 ^ (W0 >> 27);
    uint64_t vfix = v0 & ~(0xFFFFFULL << TW_WLO) & ~(0xFFFFFULL << 17);
    r.U0 = U0; r.W0 = W0; r.c2 = (W0 >> 17) & 0xFFFFF; r.K = vfix * TW_MB;
    return r;
}

// Candidate j (0 <= j < 2^16) of a unit, given w = W0 + j * (MA << 44). Returns the seed, sets lo.
HD uint64_t tw_candidate(const tw_unit &u, uint64_t j, uint64_t w, uint64_t &lo) {
    uint64_t wt = w >> TW_WLO;
    uint64_t y = u.K + ((wt * TW_MB) << TW_WLO) + (((u.c2 ^ wt) * TW_MB) << 17);
    lo = y ^ (y >> 31);
    uint64_t uu = u.U0 | (j << TW_WLO);
    uint64_t t = uu ^ (uu >> 30) ^ (uu >> 60);
    return t ^ SILVER;
}

// Same filter as passes_filter, but with lo supplied (hi computed in full).
HD bool passes_filter_lo(uint64_t s, uint64_t lo, uint64_t D, int64_t cx, int64_t cz) {
    uint32_t X32 = (uint32_t)(16 * cx), Z32 = (uint32_t)(16 * cz);
    uint64_t l = lo, h = mix((s ^ SILVER) + GOLDEN);
    nxt(l, h);
    uint32_t al = (uint32_t)(nxt(l, h) >> 32) | 1;
    nxt(l, h);
    uint32_t bl = (uint32_t)(nxt(l, h) >> 32) | 1;
    return (uint32_t)(X32 * al + Z32 * bl) == (uint32_t)(D ^ s);
}

// Unit that contains a given seed (k <= 14).
static inline uint64_t tw_locate(uint64_t seed, int k) {
    uint64_t t = seed ^ SILVER, u = t ^ (t >> 30);
    uint64_t lowpart = (u >> k) & ((1ULL << (TW_WLO - k)) - 1);
    return lowpart | ((u >> 60) << (TW_WLO - k));
}

// ---- P1-04 lean version (for P1-19): same candidates as tw_candidate, fewer instructions ----
// Within a unit only these change with j (0 <= j < 2^16):
//   t = T0 ^ (j << 44) ^ (j << 14)                      (u bits 44..59 feed t bits 44..59 and 14..29)
//   w = W0 + j * (MA << 44)  -> only the high 32 bits of w change; wt = w >> 44 = whi >> 12
//   y = K + ((wt * MB) << 44) + (((c2 ^ wt) * MB) << 17)  (first product only needs 20 low bits)
struct tw2_unit { uint64_t T0, K; uint32_t whi0, c2; };

HD tw2_unit tw2_setup(uint64_t unit, int k, uint64_t low) {
    tw_unit a = tw_setup(unit, k, low);
    tw2_unit r;
    r.T0 = a.U0 ^ (a.U0 >> 30) ^ (a.U0 >> 60);
    r.K = a.K; r.whi0 = (uint32_t)(a.W0 >> 32); r.c2 = (uint32_t)a.c2;
    return r;
}
#define TW2_STEP ((uint32_t)(TW_MA << 12))          /* high word of MA << 44 */

// whi = whi0 + j * TW2_STEP (mod 2^32). Returns the seed and sets lo.
HD uint64_t tw2_candidate(const tw2_unit &u, uint32_t j, uint32_t whi, uint64_t &lo) {
    uint32_t wt = whi >> 12;
    uint32_t p1 = (wt * (uint32_t)TW_MB) & 0xFFFFF;
    uint64_t y = u.K + ((uint64_t)p1 << 44) + (((uint64_t)(u.c2 ^ wt) * TW_MB) << 17);
    lo = y ^ (y >> 31);
    uint64_t t = u.T0 ^ ((uint64_t)j << 44) ^ ((uint64_t)j << 14);
    return t ^ SILVER;
}
