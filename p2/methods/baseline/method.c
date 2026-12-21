/*
 * Baseline: Weyl-order brute force, the bounty's reference strategy.
 * Seeds are visited as x_k = k * golden (x = seed XOR silver), so the hi mixer of x_k is the
 * lo mixer of x_{k+1}: one mixer call per seed. Constraints are evaluated with 16 byte tables.
 */
#include <stdlib.h>
#include "../../harness/p2.h"
#include "../../harness/common2.h"

#define UNIT_BITS 16
typedef struct { uint64_t T[16][256]; uint64_t inv_golden; } ctx_t;

const char *p2_name(void) { return "baseline (Weyl order)"; }

static uint64_t inv64(uint64_t a) { uint64_t x = a; for (int i = 0; i < 6; i++) x *= 2 - a * x; return x; }

void p2_prepare(p2_instance *in) {
    ctx_t *c = calloc(1, sizeof *c);
    for (int byte = 0; byte < 16; byte++)            /* byte 0..7: lo bits 8b..8b+7, 8..15: hi */
        for (int v = 0; v < 256; v++) {
            uint64_t acc = 0;
            for (int t = 0; t < 8; t++) if ((v >> t) & 1) {
                int bit = (byte & 7) * 8 + t;         /* bit index within lo or hi */
                acc ^= in->rows[(byte < 8 ? 0 : 64) + 63 - bit];
            }
            c->T[byte][v] = acc;
        }
    c->inv_golden = inv64(P2_GOLDEN);
    in->ctx = c;
}

double p2_units_log2(const p2_instance *in) { (void)in; return 64 - UNIT_BITS; }

uint64_t p2_locate(const p2_instance *in, uint64_t seed) {
    const ctx_t *c = in->ctx;
    return ((seed ^ P2_SILVER) * c->inv_golden) >> UNIT_BITS;
}

static inline uint64_t eval(const ctx_t *c, uint64_t lo, uint64_t hi) {
    uint64_t a = 0;
    for (int i = 0; i < 8; i++) a ^= c->T[i][(lo >> (8 * i)) & 255] ^ c->T[8 + i][(hi >> (8 * i)) & 255];
    return a;
}

size_t p2_search_unit(const p2_instance *in, uint64_t unit, uint64_t *out, size_t max) {
    const ctx_t *c = in->ctx;
    size_t found = 0;
    uint64_t k = unit << UNIT_BITS, x = k * P2_GOLDEN, lo = p2_mix(x);
    for (uint64_t i = 0; i < (1ULL << UNIT_BITS); i++) {
        uint64_t hi = p2_mix(x + P2_GOLDEN);
        if (eval(c, lo, hi) == in->target && found < max) out[found++] = x ^ P2_SILVER;
        lo = hi; x += P2_GOLDEN;
    }
    return found;
}

void p2_release(p2_instance *in) { free(in->ctx); in->ctx = NULL; }
