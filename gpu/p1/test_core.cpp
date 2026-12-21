// CPU check of p1_core.cuh against the bounty's reference formula (no GPU needed).
//   g++ -O2 -o test_core test_core.cpp && ./test_core
#include <cstdio>
#include <random>
#include "p1_core.cuh"

static uint64_t ref_decoration(uint64_t s, int64_t cx, int64_t cz) {   // worldtodecoration.cpp, verbatim logic
    uint64_t t = s ^ SILVER, l = mix(t), h = mix(t + GOLDEN);
    auto nl = [&]() { int32_t hi = (int32_t)(nxt(l, h) >> 32), lo = (int32_t)(nxt(l, h) >> 32);
                      return (int64_t)(((uint64_t)(int64_t)hi) << 32) + (int64_t)lo; };
    int64_t a = nl() | 1, b = nl() | 1;
    return (uint64_t)((16 * cx * a + 16 * cz * b) ^ (int64_t)s);
}

int main() {
    std::mt19937_64 r(1);
    int bad = 0;
    for (int i = 0; i < 200000; i++) {
        uint64_t s = r();
        int64_t cx = (int64_t)(r() % 2000001) - 1000000, cz = (int64_t)(r() % 2000001) - 1000000;
        if (i % 3 == 0) cx <<= r() % 12;          // plenty of even coordinates
        if (i % 5 == 0) cz = 0;
        uint64_t D = ref_decoration(s, cx, cz);
        if (decoration(s, cx, cz) != D) bad++;
        if (!passes_filter(s, D, cx, cz)) bad++;
        if ((s & 31) != baseline_low(D, cx, cz)) bad++;
        uint64_t low; int k = coord_bits(D, cx, cz, &low);
        if (k && (s & (k == 64 ? ~0ULL : (1ULL << k) - 1)) != low) bad++;
        if (k < 5 && k != 0) bad++;
    }
    int tested = 0;
    // P1-04 top-window: the unit tw_locate picks must contain the seed, and the lo shortcut must equal mix(t).
    for (int i = 0; i < 300; i++) {
        uint64_t s = r();
        int64_t cx = ((int64_t)(r() % 2001) - 1000) << (1 + r() % 9), cz = ((int64_t)(r() % 2001) - 1000) << (1 + r() % 9);
        uint64_t D = ref_decoration(s, cx, cz), low; int k = coord_bits(D, cx, cz, &low);
        if (k < 6 || k > 14) continue;
        tw_unit u = tw_setup(tw_locate(s, k), k, low);
        uint64_t w = u.W0, step = TW_MA << TW_WLO; int hit = 0;
        for (uint64_t j = 0; j < (1ULL << TW_WIN); j++, w += step) {
            uint64_t lo, c = tw_candidate(u, j, w, lo);
            if (lo != mix(c ^ SILVER) || (c & ((1ULL << k) - 1)) != low) { bad++; break; }
            { tw2_unit u2 = tw2_setup(tw_locate(s, k), k, low); uint64_t lo2;
              uint64_t c2 = tw2_candidate(u2, (uint32_t)j, u2.whi0 + (uint32_t)j * TW2_STEP, lo2);
              if (c2 != c || lo2 != lo) { bad++; break; } }
            if (c == s && passes_filter_lo(c, lo, D, cx, cz) && decoration(c, cx, cz) == D) hit = 1;
        }
        if (!hit) bad++;
        tested++;
    }
    // Known reference values from worldtodecoration.cpp
    if (ref_decoration(123456789012ULL, 3, -7) != (uint64_t)2670271923735357332LL) bad++;
    printf(bad ? "FAILED: %d mismatches\n" : "all checks passed (200000 random cases, %d top-window units)\n", bad ? bad : tested);
    return bad != 0;
}
