/* Shared helpers: the exact forward map (world seed -> decoration seed). */
#ifndef P1_COMMON_H
#define P1_COMMON_H
#include <stdint.h>

#define P1_SILVER 0x6A09E667F3BCC909ULL
#define P1_GOLDEN 0x9E3779B97F4A7C15ULL

static inline uint64_t p1_rotl(uint64_t x, int r) { return (x << r) | (x >> (64 - r)); }

static inline uint64_t p1_mix(uint64_t z) {
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

static inline uint64_t p1_next(uint64_t *lo, uint64_t *hi) {
    uint64_t l = *lo, h = *hi, out = p1_rotl(l + h, 17) + l;
    h ^= l;
    *lo = p1_rotl(l, 49) ^ h ^ (h << 21);
    *hi = p1_rotl(h, 28);
    return out;
}

static inline int64_t p1_next_long_j(uint64_t *lo, uint64_t *hi) {
    int32_t h = (int32_t)(p1_next(lo, hi) >> 32);
    int32_t l = (int32_t)(p1_next(lo, hi) >> 32);
    return (int64_t)((uint64_t)(int64_t)h << 32) + (int64_t)l;
}

/* Exact Minecraft 1.18+ decoration seed for world seed s at chunk (cx, cz). */
static inline uint64_t p1_decoration(uint64_t s, int64_t cx, int64_t cz) {
    uint64_t t = s ^ P1_SILVER, lo = p1_mix(t), hi = p1_mix(t + P1_GOLDEN);
    uint64_t a = (uint64_t)(p1_next_long_j(&lo, &hi) | 1);
    uint64_t b = (uint64_t)(p1_next_long_j(&lo, &hi) | 1);
    return ((uint64_t)(16 * cx) * a + (uint64_t)(16 * cz) * b) ^ s;
}
#endif
