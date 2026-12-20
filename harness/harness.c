/*
 * Problem 1 harness. Linked with one method (methods/<name>/method.c).
 *   harness check [n]   correctness on n planted instances (default 300)
 *   harness bench       projected single-core runtime over a fixed instance set
 * Prints one JSON object on stdout.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "p1.h"
#include "common.h"

#define BOUND 1875000
#define MAXOUT 64

static uint64_t rng_state;
static uint64_t rnd(void) { rng_state += P1_GOLDEN; return p1_mix(rng_state); }
static int64_t coord(int kind) {
    int64_t v = (int64_t)(rnd() % (2 * BOUND + 1)) - BOUND;
    if (kind == 1) v &= ~(int64_t)((1 << (1 + rnd() % 8)) - 1);   /* force factors of 2 */
    if (kind == 2) v = 0;
    return v;
}
static double now(void) {
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec * 1e-9;
}

static int check(int n) {
    rng_state = 0xC0FFEE;
    uint64_t out[MAXOUT];
    for (int k = 0; k < n; k++) {
        p1_instance in = {0};
        uint64_t s = rnd();
        int kx = k % 5 == 1 ? 1 : (k % 23 == 3 ? 2 : 0), kz = k % 5 == 1 ? 1 : (k % 29 == 4 ? 2 : 0);
        in.cx = coord(kx); in.cz = coord(kz);
        in.D = p1_decoration(s, in.cx, in.cz);
        p1_prepare(&in);
        double ul = p1_units_log2(&in);
        uint64_t unit = p1_locate(&in, s);
        if (ul < 63 && unit >= (1ULL << (int)ceil(ul))) {
            printf("{\"ok\":false,\"error\":\"locate returned unit %llu outside 2^%.2f units\",\"instance\":%d}\n",
                   (unsigned long long)unit, ul, k);
            return 1;
        }
        size_t got = p1_search_unit(&in, unit, out, MAXOUT);
        int seen = 0;
        for (size_t i = 0; i < got; i++) {
            if (out[i] == s) seen = 1;
            if (p1_decoration(out[i], in.cx, in.cz) != in.D) {
                printf("{\"ok\":false,\"error\":\"false positive %llu\",\"instance\":%d}\n",
                       (unsigned long long)out[i], k);
                return 1;
            }
        }
        if (!seen) {
            printf("{\"ok\":false,\"error\":\"planted seed %llu not found at chunk (%lld,%lld)\",\"instance\":%d}\n",
                   (unsigned long long)s, (long long)in.cx, (long long)in.cz, k);
            return 1;
        }
        p1_release(&in);
    }
    printf("{\"ok\":true,\"instances\":%d,\"method\":\"%s\"}\n", n, p1_name());
    return 0;
}

static int bench(void) {
    rng_state = 0xBE7C4;               /* fixed instance set: uniform random coordinates */
    const int INST = 96, UNITS = 24;
    uint64_t out[MAXOUT];
    double total = 0, wall = now();
    for (int k = 0; k < INST; k++) {
        p1_instance in = {0};
        uint64_t s = rnd();
        in.cx = coord(0); in.cz = coord(0);
        in.D = p1_decoration(s, in.cx, in.cz);
        p1_prepare(&in);
        double ul = p1_units_log2(&in), spent = 0;
        uint64_t nunits = ul >= 64 ? ~0ULL : (uint64_t)ldexp(1.0, (int)floor(ul));
        for (int u = 0; u < UNITS; u++) {
            uint64_t unit = nunits ? rnd() % nunits : 0;
            double t0 = now();
            p1_search_unit(&in, unit, out, MAXOUT);
            spent += now() - t0;
        }
        total += spent / UNITS * pow(2.0, ul);
        p1_release(&in);
    }
    double mean = total / INST;
    printf("{\"method\":\"%s\",\"projected_core_seconds\":%.6e,\"log2_seconds\":%.4f,\"bench_wall\":%.2f}\n",
           p1_name(), mean, log2(mean), now() - wall);
    return 0;
}

int main(int argc, char **argv) {
    if (argc >= 2 && !strcmp(argv[1], "check")) return check(argc >= 3 ? atoi(argv[2]) : 300);
    if (argc >= 2 && !strcmp(argv[1], "bench")) return bench();
    fprintf(stderr, "usage: %s check [n] | bench\n", argv[0]);
    return 2;
}
