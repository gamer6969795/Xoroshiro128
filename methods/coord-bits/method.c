/*
 * P1-01: fixed low bits from even coordinates.
 * With p = v2(16*cx), q = v2(16*cz), m = min(p, q), the low m+1 bits of the world seed are
 * D XOR K, where K = 2^m if p != q, else 0. Otherwise identical to the baseline.
 */
#include <stdlib.h>
#include "../../harness/p1.h"
#include "../../harness/common.h"

typedef struct { int k, unit_bits, trivial; uint64_t low, X, Z; } ctx_t;

static int v2(int64_t n) { return n == 0 ? 99 : __builtin_ctzll((uint64_t)n); }

const char *p1_name(void) { return "coordinate low bits (P1-01)"; }

void p1_prepare(p1_instance *in) {
    ctx_t *c = calloc(1, sizeof *c);
    c->X = (uint64_t)(16 * in->cx);
    c->Z = (uint64_t)(16 * in->cz);
    int p = v2(16 * in->cx), q = v2(16 * in->cz), m = p < q ? p : q;
    if (m == 99) {           /* chunk (0,0): decoration seed == world seed */
        c->trivial = 1;
    } else {
        c->k = m + 1;
        c->low = (in->D ^ (p != q ? (1ULL << m) : 0)) & ((1ULL << c->k) - 1);
        c->unit_bits = 64 - c->k < 16 ? 64 - c->k : 16;
    }
    in->ctx = c;
}

double p1_units_log2(const p1_instance *in) {
    const ctx_t *c = in->ctx;
    return c->trivial ? 0 : 64 - c->k - c->unit_bits;
}

uint64_t p1_locate(const p1_instance *in, uint64_t seed) {
    const ctx_t *c = in->ctx;
    return c->trivial ? 0 : seed >> (c->k + c->unit_bits);
}

size_t p1_search_unit(const p1_instance *in, uint64_t unit, uint64_t *out, size_t max) {
    const ctx_t *c = in->ctx;
    if (c->trivial) { if (max) out[0] = in->D; return max ? 1 : 0; }
    size_t found = 0;
    uint32_t X32 = (uint32_t)c->X, Z32 = (uint32_t)c->Z;
    for (uint64_t i = 0; i < (1ULL << c->unit_bits); i++) {
        uint64_t s = (((unit << c->unit_bits) | i) << c->k) | c->low;
        uint64_t t = s ^ P1_SILVER, lo = p1_mix(t), hi = p1_mix(t + P1_GOLDEN);
        p1_next(&lo, &hi);
        uint32_t al = (uint32_t)(p1_next(&lo, &hi) >> 32) | 1;
        p1_next(&lo, &hi);
        uint32_t bl = (uint32_t)(p1_next(&lo, &hi) >> 32) | 1;
        if ((uint32_t)(X32 * al + Z32 * bl) != (uint32_t)(in->D ^ s)) continue;
        if (p1_decoration(s, in->cx, in->cz) == in->D && found < max) out[found++] = s;
    }
    return found;
}

void p1_release(p1_instance *in) { free(in->ctx); in->ctx = NULL; }
