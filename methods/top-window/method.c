/*
 * P1-04 + P1-01: nearly free lo mixer by top-window enumeration, with coordinate low bits.
 *
 * Mixer input t = seed ^ SILVER, u = t ^ (t >> 30), w = u*A, v = w ^ (w >> 27), y = v*B, lo = y ^ (y >> 31).
 * A unit is one block of 2^16 candidates that differ only in u bits 44..59. Then
 *   - u = U0 + (j << 44), so w = W0 + j*(A << 44): one add per step instead of a multiply;
 *   - t changes only in bits 44..59 and 14..29, so the k <= 14 fixed low seed bits stay fixed;
 *   - v differs from a fixed value only in bits 44..63 (= w >> 44) and 17..36 (= c2 ^ (w >> 44)),
 *     so y = K + ((wt*B) << 44) + (((c2 ^ wt)*B) << 17), with K computed once per block.
 * The hi mixer (input t + golden) still needs a full evaluation. For k > 14 (both coordinates
 * divisible by 512) it falls back to the plain coordinate-bits enumeration.
 */
#include <stdlib.h>
#include "../../harness/p1.h"
#include "../../harness/common.h"

#define WIN 16                       /* window bits 44..59 */
#define WLO 44
#define MA 0xBF58476D1CE4E5B9ULL
#define MB 0x94D049BB133111EBULL

typedef struct { int k, trivial, fallback, ub; uint64_t low, X, Z; } ctx_t;

static int v2(int64_t n) { return n == 0 ? 99 : __builtin_ctzll((uint64_t)n); }

const char *p1_name(void) { return "top-window lo mixer + coordinate bits (P1-04 + P1-01)"; }

void p1_prepare(p1_instance *in) {
    ctx_t *c = calloc(1, sizeof *c);
    c->X = (uint64_t)(16 * in->cx);
    c->Z = (uint64_t)(16 * in->cz);
    int p = v2(16 * in->cx), q = v2(16 * in->cz), m = p < q ? p : q;
    if (m == 99) { c->trivial = 1; in->ctx = c; return; }
    c->k = m + 1;
    c->low = (in->D ^ (p != q ? (1ULL << m) : 0)) & ((1ULL << c->k) - 1);
    c->fallback = c->k > 14;
    c->ub = 64 - c->k < 16 ? 64 - c->k : 16;   /* fallback unit bits */
    in->ctx = c;
}

double p1_units_log2(const p1_instance *in) {
    const ctx_t *c = in->ctx;
    if (c->trivial) return 0;
    if (c->fallback) return 64 - c->k - c->ub;
    return 64 - c->k - WIN;
}

/* u bits used as the unit index: u[k..43] then u[60..63] */
static inline uint64_t unit_of_u(const ctx_t *c, uint64_t u) {
    uint64_t lowpart = (u >> c->k) & ((1ULL << (WLO - c->k)) - 1);
    return lowpart | ((u >> 60) << (WLO - c->k));
}

uint64_t p1_locate(const p1_instance *in, uint64_t seed) {
    const ctx_t *c = in->ctx;
    if (c->trivial) return 0;
    if (c->fallback) return seed >> (c->k + c->ub);
    uint64_t t = seed ^ P1_SILVER, u = t ^ (t >> 30);
    return unit_of_u(c, u);
}

static inline int check(const ctx_t *c, const p1_instance *in, uint64_t s, uint64_t lo, uint64_t hi) {
    uint32_t X32 = (uint32_t)c->X, Z32 = (uint32_t)c->Z;
    p1_next(&lo, &hi);
    uint32_t al = (uint32_t)(p1_next(&lo, &hi) >> 32) | 1;
    p1_next(&lo, &hi);
    uint32_t bl = (uint32_t)(p1_next(&lo, &hi) >> 32) | 1;
    if ((uint32_t)(X32 * al + Z32 * bl) != (uint32_t)(in->D ^ s)) return 0;
    return p1_decoration(s, in->cx, in->cz) == in->D;
}

size_t p1_search_unit(const p1_instance *in, uint64_t unit, uint64_t *out, size_t max) {
    const ctx_t *c = in->ctx;
    size_t found = 0;
    if (c->trivial) { if (max) out[0] = in->D; return max ? 1 : 0; }
    if (c->fallback) {
        for (uint64_t i = 0; i < (1ULL << c->ub); i++) {
            uint64_t s = (((unit << c->ub) | i) << c->k) | c->low, t = s ^ P1_SILVER;
            if (check(c, in, s, p1_mix(t), p1_mix(t + P1_GOLDEN)) && found < max) out[found++] = s;
        }
        return found;
    }
    /* Rebuild U0: free bits from the unit, window zero, then solve u[0..k-1] so t's low k bits are fixed. */
    int k = c->k;
    uint64_t U0 = ((unit & ((1ULL << (WLO - k)) - 1)) << k) | ((unit >> (WLO - k)) << 60);
    uint64_t tlow = (c->low ^ P1_SILVER) & ((1ULL << k) - 1);
    /* t = u ^ (u >> 30) ^ (u >> 60); low k bits of (u>>30)^(u>>60) don't depend on u[0..k-1] (k <= 14) */
    uint64_t mixlow = ((U0 >> 30) ^ (U0 >> 60)) & ((1ULL << k) - 1);
    U0 |= tlow ^ mixlow;

    uint64_t W0 = U0 * MA, step = MA << WLO;
    uint64_t c2 = (W0 >> 17) & 0xFFFFF;                     /* w bits 17..36, fixed in the block */
    uint64_t v0 = W0 ^ (W0 >> 27);
    uint64_t vfix = v0 & ~(0xFFFFFULL << WLO) & ~(0xFFFFFULL << 17);
    uint64_t K = vfix * MB;
    uint64_t w = W0;
    for (uint64_t j = 0; j < (1ULL << WIN); j++, w += step) {
        uint64_t wt = w >> WLO;                             /* 20 bits */
        uint64_t y = K + ((wt * MB) << WLO) + (((c2 ^ wt) * MB) << 17);
        uint64_t lo = y ^ (y >> 31);
        uint64_t u = U0 | (j << WLO);
        uint64_t t = u ^ (u >> 30) ^ (u >> 60);
        uint64_t s = t ^ P1_SILVER;
        uint64_t hi = p1_mix(t + P1_GOLDEN);
        if (check(c, in, s, lo, hi) && found < max) out[found++] = s;
    }
    return found;
}

void p1_release(p1_instance *in) { free(in->ctx); in->ctx = NULL; }
