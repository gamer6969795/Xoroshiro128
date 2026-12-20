/*
 * Baseline: CPU port of the bounty's decorationreverse.cu.
 * Fixes the low 5 bits of the world seed, then for each candidate checks the low 32 bits
 * of a*X + b*Z (needs only the top halves of outputs 2 and 4) before a full check.
 */
#include <stdlib.h>
#include "../../harness/p1.h"
#include "../../harness/common.h"

#define UNIT_BITS 16

typedef struct { uint64_t low5, X, Z; } ctx_t;

const char *p1_name(void) { return "baseline (5 fixed bits)"; }

void p1_prepare(p1_instance *in) {
    ctx_t *c = malloc(sizeof *c);
    c->X = (uint64_t)(16 * in->cx);
    c->Z = (uint64_t)(16 * in->cz);
    c->low5 = (in->D + c->X + c->Z) & 31;
    in->ctx = c;
}

double p1_units_log2(const p1_instance *in) { (void)in; return 59 - UNIT_BITS; }

uint64_t p1_locate(const p1_instance *in, uint64_t seed) { (void)in; return seed >> (5 + UNIT_BITS); }

size_t p1_search_unit(const p1_instance *in, uint64_t unit, uint64_t *out, size_t max) {
    const ctx_t *c = in->ctx;
    size_t found = 0;
    uint32_t X32 = (uint32_t)c->X, Z32 = (uint32_t)c->Z;
    for (uint64_t i = 0; i < (1ULL << UNIT_BITS); i++) {
        uint64_t s = (((unit << UNIT_BITS) | i) << 5) | c->low5;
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
