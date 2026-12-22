# Problem 2 CPU experiments (2026-12-22)

All use the real splitMix64 constants. Build each with `gcc -O3 -march=native file.c` (or `g++ -O2 rank.cpp`); each runs in under a second.

| File | Task | What it checks | Result |
| --- | --- | --- | --- |
| `p2_08.c` | P2-08 | Vary i6 = b[31..36] over 64 values with c_lo and w fixed (2,000,000 bases); then only 32 values (b[31] fixed) | 6-bit: d[0..57] never change, d[58] = old d[58] xor i6 bit 0 (0 failures). 5-bit: d[0..58] never change, d[59] = old d[59] xor i5 bit 0 (0 failures) |
| `p2_08k.c` | P2-08, P2-10 | Same test for block sizes k = 13, 14, 15, 16 (500,000 bases each) | Same at every k: 5-bit i6 leaves 4 unknown d bits |
| `rank.cpp` | P2-08 | The solver's own elimination on 20,000 random instances, eliminating d[59..63] vs d[60..63] plus D[24..63] | 19 primary forms (6-bit) vs 20 (5-bit) on every instance |
| `p2_09.c` | P2-09 | Block collapse structure; affine forms of D[0..22] in the mid bits | 1,106 probes/block (14.8x); ~13 distinct probes per mid over its 16 rows; no linear form of D[0..22] is affine in the mid (rank 23 in all 200 blocks) |
| `p2_09b.c` | P2-09 | B = R0 + rho*M1 + (j<<20)*M1: is any linear form of D[0..22] = g(rho) xor h(j)? | Mixed differences span all 23 dimensions in every one of 300 blocks, for 1024, 32 and 8 j values: no separable form |
| `p2_09c.c` | P2-09 | Per-bit rate at which mixed differences vanish | D[0] 0.645, D[1] 0.654, D[2] 0.572, then 0.50-0.52 (random) from D[4] up |
