/* Exact xSetSeed and the constraint evaluation. */
#ifndef P2_COMMON_H
#define P2_COMMON_H
#include <stdint.h>
#include "p2.h"
#define P2_SILVER 0x6A09E667F3BCC909ULL
#define P2_GOLDEN 0x9E3779B97F4A7C15ULL
static inline uint64_t p2_mix(uint64_t z) {
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}
static inline void p2_xsetseed(uint64_t s, uint64_t *lo, uint64_t *hi) {
    uint64_t x = s ^ P2_SILVER;
    *lo = p2_mix(x); *hi = p2_mix(x + P2_GOLDEN);
}
/* Reference evaluation (slow, bit by bit). */
static inline uint64_t p2_eval_ref(const p2_instance *in, uint64_t lo, uint64_t hi) {
    uint64_t acc = 0;
    for (int j = 0; j < 64; j++) if ((lo >> (63 - j)) & 1) acc ^= in->rows[j];
    for (int j = 0; j < 64; j++) if ((hi >> (63 - j)) & 1) acc ^= in->rows[64 + j];
    return acc;
}
#endif
