/*
 * pq-pack: Weyl-order brute force (same units as the baseline) with half the table lookups.
 *
 * In Weyl order each mixer output w is used twice: as hi of seed k and as lo of seed k+1.
 * The baseline looks w up twice (8 lo-tables, then later 8 hi-tables). Here one 8-lookup pass
 * returns both contributions packed in one word: low half = constraints from w as lo (P),
 * high half = constraints from w as hi (Q), for the first PQ_BITS constraints. Seed k passes
 * the prefilter iff P(w_k) ^ Q(w_{k+1}) == target on those bits; survivors (rate 2^-PQ_BITS)
 * get the full 64-constraint check.
 */
#include <stdlib.h>
#include "../../harness/p2.h"
#include "../../harness/common2.h"

#define UNIT_BITS 16
#ifndef PQ_BITS
#define PQ_BITS 16
#endif
#if PQ_BITS == 16
typedef uint32_t pq_t;
#else
typedef uint64_t pq_t;   /* PQ_BITS == 32 */
#endif
#define PQ_MASK ((1ULL << PQ_BITS) - 1)

#ifndef PQ_CHUNK
#define PQ_CHUNK 13   /* 5 lookups of 8192 x u32 (160 KB, L2); best of 8,10,11,12,13,16 on a Xeon */
#endif
#define NCH ((64 + PQ_CHUNK - 1) / PQ_CHUNK)
typedef struct { pq_t PQ[NCH][1 << PQ_CHUNK]; uint64_t T[16][256]; uint64_t inv_golden; } ctx_t;

const char *p2_name(void) { return "pq-pack (one lookup pass per mixer output)"; }

static uint64_t inv64(uint64_t a) { uint64_t x = a; for (int i = 0; i < 6; i++) x *= 2 - a * x; return x; }

void p2_prepare(p2_instance *in) {
    ctx_t *c = aligned_alloc(64, (sizeof(ctx_t) + 63) & ~(size_t)63);
    for (int byte = 0; byte < 16; byte++)
        for (int v = 0; v < 256; v++) {
            uint64_t acc = 0;
            for (int t = 0; t < 8; t++) if ((v >> t) & 1) {
                int bit = (byte & 7) * 8 + t;
                acc ^= in->rows[(byte < 8 ? 0 : 64) + 63 - bit];
            }
            c->T[byte][v] = acc;
        }
    for (int ch = 0; ch < NCH; ch++)
        for (int v = 0; v < (1 << PQ_CHUNK); v++) {
            uint64_t p = 0, q = 0;
            for (int t = 0; t < PQ_CHUNK; t++) {
                int bit = ch * PQ_CHUNK + t;
                if (bit < 64 && ((v >> t) & 1)) { p ^= in->rows[63 - bit]; q ^= in->rows[127 - bit]; }
            }
            c->PQ[ch][v] = (pq_t)((p & PQ_MASK) | ((q & PQ_MASK) << PQ_BITS));
        }
    c->inv_golden = inv64(P2_GOLDEN);
    in->ctx = c;
}

double p2_units_log2(const p2_instance *in) { (void)in; return 64 - UNIT_BITS; }

uint64_t p2_locate(const p2_instance *in, uint64_t seed) {
    const ctx_t *c = in->ctx;
    return ((seed ^ P2_SILVER) * c->inv_golden) >> UNIT_BITS;
}

static inline pq_t look(const ctx_t *c, uint64_t w) {
    pq_t a = 0;
    for (int i = 0; i < NCH; i++) a ^= c->PQ[i][(w >> (PQ_CHUNK * i)) & ((1u << PQ_CHUNK) - 1)];
    return a;
}

static inline uint64_t eval(const ctx_t *c, uint64_t lo, uint64_t hi) {
    uint64_t a = 0;
    for (int i = 0; i < 8; i++) a ^= c->T[i][(lo >> (8 * i)) & 255] ^ c->T[8 + i][(hi >> (8 * i)) & 255];
    return a;
}

size_t p2_search_unit(const p2_instance *in, uint64_t unit, uint64_t *out, size_t max) {
    const ctx_t *c = in->ctx;
    const pq_t tgt = (pq_t)(in->target & PQ_MASK);
    size_t found = 0;
    uint64_t x = (unit << UNIT_BITS) * P2_GOLDEN, w = p2_mix(x);
    pq_t pq = look(c, w);
    for (uint64_t i = 0; i < (1ULL << UNIT_BITS); i++) {
        uint64_t w1 = p2_mix(x + P2_GOLDEN);
        pq_t pq1 = look(c, w1);
        if ((pq_t)((pq ^ (pq1 >> PQ_BITS)) & PQ_MASK) == tgt
            && eval(c, w, w1) == in->target && found < max) out[found++] = x ^ P2_SILVER;
        w = w1; pq = pq1; x += P2_GOLDEN;
    }
    return found;
}

void p2_release(p2_instance *in) { free(in->ctx); in->ctx = NULL; }
