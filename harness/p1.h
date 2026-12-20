/*
 * Interface every Problem 1 method implements (methods/<name>/method.c).
 *
 * A method splits its search for one instance into 2^p1_units_log2() work units.
 * The harness checks correctness by planting a world seed, asking the method which
 * unit would contain it (p1_locate), searching only that unit, and requiring the seed
 * to come back. It projects total runtime as (time per unit) x (number of units).
 */
#ifndef P1_H
#define P1_H
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint64_t D;        /* decoration seed */
    int64_t cx, cz;    /* chunk coordinates, |value| <= 1,875,000 */
    void *ctx;         /* method-private state, set by p1_prepare */
} p1_instance;

/* Short human-readable name. */
const char *p1_name(void);

/* Per-instance setup (precomputation). May allocate ctx. Not timed separately. */
void p1_prepare(p1_instance *in);

/* log2 of the number of work units for this instance (may be fractional). */
double p1_units_log2(const p1_instance *in);

/* Index of the work unit that would find `seed`, assuming seed is a true solution. */
uint64_t p1_locate(const p1_instance *in, uint64_t seed);

/* Search one unit. Write matching world seeds to out (at most max); return how many
 * were found. Every returned seed must truly produce D at (cx, cz). */
size_t p1_search_unit(const p1_instance *in, uint64_t unit, uint64_t *out, size_t max);

/* Free anything p1_prepare allocated. */
void p1_release(p1_instance *in);

#endif
