/*
 * Interface every Problem 2 method implements (p2/methods/<name>/method.c).
 *
 * Instance: 64 GF(2) linear constraints on xSetSeed(seed) = (lo, hi), 128 output bits.
 * rows[j] is a 64-bit mask over the constraints for output bit j, in the bounty's file order:
 * j = 0..63 are bits 63..0 of lo (row 0 = MSB of lo), j = 64..127 are bits 63..0 of hi.
 * A seed satisfies the instance when XOR of rows[j] over the set output bits == target.
 *
 * Same work-unit contract as Problem 1: the harness plants a seed, asks p2_locate for its
 * unit, searches only that unit, and requires the seed back.
 */
#ifndef P2_H
#define P2_H
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint64_t target;
    uint64_t rows[128];
    void *ctx;
} p2_instance;

const char *p2_name(void);
void p2_prepare(p2_instance *in);
double p2_units_log2(const p2_instance *in);
uint64_t p2_locate(const p2_instance *in, uint64_t seed);
size_t p2_search_unit(const p2_instance *in, uint64_t unit, uint64_t *out, size_t max);
void p2_release(p2_instance *in);
#endif
