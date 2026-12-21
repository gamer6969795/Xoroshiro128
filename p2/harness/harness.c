/*
 * Problem 2 harness. Linked with one method (p2/methods/<name>/method.c).
 *   harness check [n]   correctness on n planted instances (default 200)
 *   harness bench       projected single-core runtime over a fixed instance set
 * Prints one JSON object on stdout.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "p2.h"
#include "common2.h"

#define MAXOUT 64
static uint64_t rng_state;
static uint64_t rnd(void) { rng_state += P2_GOLDEN; return p2_mix(rng_state); }
static double now(void) { struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); return ts.tv_sec + ts.tv_nsec * 1e-9; }

static uint64_t plant(p2_instance *in, int kind) {
    for (int j = 0; j < 128; j++) in->rows[j] = rnd();
    if (kind == 1)                                   /* rank-deficient: some constraints unused */
        for (int j = 0; j < 128; j++) in->rows[j] &= 0x00FFFFFFFFFFFFFFULL;
    if (kind == 2)                                   /* constraints only on lo */
        for (int j = 64; j < 128; j++) in->rows[j] = 0;
    uint64_t s = rnd(), lo, hi;
    if (kind == 3) s = (rnd() & 1) ? 0 : ~0ULL;      /* boundary seeds */
    p2_xsetseed(s, &lo, &hi);
    in->target = p2_eval_ref(in, lo, hi);
    return s;
}

static int check(int n) {
    rng_state = 0x5EED2;
    uint64_t out[MAXOUT];
    for (int k = 0; k < n; k++) {
        p2_instance in = {0};
        uint64_t s = plant(&in, k % 17 == 5 ? 1 : k % 19 == 7 ? 2 : k % 23 == 11 ? 3 : 0);
        p2_prepare(&in);
        double ul = p2_units_log2(&in);
        uint64_t unit = p2_locate(&in, s);
        if (ul < 63 && unit >= (1ULL << (int)ceil(ul))) {
            printf("{\"ok\":false,\"error\":\"locate returned unit %llu outside 2^%.2f units\",\"instance\":%d}\n",
                   (unsigned long long)unit, ul, k);
            return 1;
        }
        size_t got = p2_search_unit(&in, unit, out, MAXOUT);
        int seen = 0;
        for (size_t i = 0; i < got; i++) {
            uint64_t lo, hi;
            p2_xsetseed(out[i], &lo, &hi);
            if (p2_eval_ref(&in, lo, hi) != in.target) {
                printf("{\"ok\":false,\"error\":\"false positive %llu\",\"instance\":%d}\n", (unsigned long long)out[i], k);
                return 1;
            }
            if (out[i] == s) seen = 1;
        }
        if (!seen && got < MAXOUT) {
            printf("{\"ok\":false,\"error\":\"planted seed %llu not found\",\"instance\":%d}\n", (unsigned long long)s, k);
            return 1;
        }
        p2_release(&in);
    }
    printf("{\"ok\":true,\"instances\":%d,\"method\":\"%s\"}\n", n, p2_name());
    return 0;
}

static int bench(void) {
    rng_state = 0xBE7C42;
    const int INST = 32, UNITS = 24;
    uint64_t out[MAXOUT];
    double total = 0, wall = now();
    for (int k = 0; k < INST; k++) {
        p2_instance in = {0};
        plant(&in, 0);
        p2_prepare(&in);
        double ul = p2_units_log2(&in), spent = 0;
        uint64_t nunits = ul >= 64 ? ~0ULL : (uint64_t)ldexp(1.0, (int)floor(ul));
        for (int u = 0; u < UNITS; u++) {
            uint64_t unit = nunits ? rnd() % nunits : 0;
            double t0 = now();
            p2_search_unit(&in, unit, out, MAXOUT);
            spent += now() - t0;
        }
        total += spent / UNITS * pow(2.0, ul);
        p2_release(&in);
    }
    double mean = total / INST;
    printf("{\"method\":\"%s\",\"projected_core_seconds\":%.6e,\"log2_seconds\":%.4f,\"bench_wall\":%.2f}\n",
           p2_name(), mean, log2(mean), now() - wall);
    return 0;
}

int main(int argc, char **argv) {
    if (argc >= 2 && !strcmp(argv[1], "check")) return check(argc >= 3 ? atoi(argv[2]) : 200);
    if (argc >= 2 && !strcmp(argv[1], "bench")) return bench();
    fprintf(stderr, "usage: %s check [n] | bench\n", argv[0]);
    return 2;
}
