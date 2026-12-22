# Is xsetseed-research near optimal?

[Sightem/xsetseed-research](https://github.com/Sightem/xsetseed-research) solves bounty Problem 2 (recover the seed from 64 linear constraints on `xSetSeed`'s output) about 16-18x faster than brute force on an RTX 4090. This page records what has been tried to beat it, with evidence, and what is still open.

**Summary.** Inside its framework, every adjustable part we tested is already at its best setting. No general proof that it can't be beaten is possible (that would settle P vs NP), but within the framework the remaining room is small. The most promising lead is hardware efficiency, not the algorithm.

## The framework in one paragraph

Each seed's mixer runs on two inputs, x and x + golden ("left" and "right" branches). The solver groups seeds into blocks that share the low 50 bits of b (the left branch's first-multiply output) and differ only in its top 14 bits. Inside a block the right branch collapses: 16,384 seeds need only about 1,070 distinct right-branch computations ("probes"). Each probe learns 24 bits of the right branch's output; together with a precomputed left-branch table, Gaussian elimination gives 19 linear checks that fit exactly in 64 KB of GPU shared memory, so most probes are rejected by one lookup.

## What we tested

All numbers are exact counts of distinct right-branch states over random blocks (400 blocks per row unless noted). At block size 14 our count, 1,081 probes per block, matches the paper's exact 1,069.3.

### Block size

The collapse depends on how many low bits of the right-branch value B a probe must know, not on block size k:

| Bits of B known | k = 14 | k = 15 | k = 16 |
| --- | --- | --- | --- |
| B[0..48] (18 checks) | 15.2x | 19.0x | 19.0x |
| B[0..49] (19 checks, the paper's choice) | 15.2x | 15.3x | 15.3x |
| B[0..50] (20 checks) | 12.4x | 12.4x | 12.3x |

Bigger blocks only look better when they quietly drop a known bit, which costs a linear check.

### Which bits of b are free

The paper varies the top 14 bits of b. Other choices of 14 free bits (60 blocks each):

| Free bits of b | Collapse |
| --- | --- |
| 40-53 | 1.03x |
| 44-57 | 1.27x |
| 46-59 | 1.97x |
| 48-61 | 4.74x |
| 49-62 | 8.66x |
| **50-63 (paper)** | **16.3x** |

A greedy search that swaps any one of the 14 positions for any of the other 50, repeatedly, never beats 16.5x. Reason: a multiply carries every changed bit upward, so only free bits at the very top leave the low bits the probe needs mostly untouched.

### Trading probes for filter hits

With 19 checks fixed, the share of probes that pass the filter grows with block size (table size / 2^19):

| Option | Probes per seed | Filter hits per seed |
| --- | --- | --- |
| Paper: k = 14 | 1x | 1x |
| k = 13 | 1.22x | 0.61x |
| k = 15, narrower amortization to keep 19 checks | 0.80x | 1.59x |

Which is fastest depends on how much a filter hit costs relative to a probe on the GPU. That can't be measured without a GPU; see the open question below.

## Sharing probes between blocks

A block's seeds form a coset of a 14-dimensional space W, and two seeds need the same probe exactly when their right-branch values differ by a vector of W. Each probe state is needed about 2^10 times across the whole search, so sharing probes between blocks would be a large win. Measured overlap of probe sets (30 blocks each):

| Change to b0 | Overlap |
| --- | --- |
| Any single bit flip, bits 0-49 (includes the i6 bits 31-36 that share a left table) | 0.000 |
| Shifts b0 + 2^j, j = 0, 7, 14, ..., 49 | 0.000 |

Shared probes only arise through accidental carry coincidences, so the blocks needing a given probe are scattered with no structure to group them by. The reflection symmetry (T -> REFLECT - T) pairs unrelated blocks, so it doesn't help either.

## Hardware headroom

The paper's 256-chunk run does about 386 billion probes per second (5,917 GSPS / 15.32). At its 15.6 instructions per probe that is roughly 17-35% of an RTX 4090's issue capacity (17% against total issue rate, 35% against the integer units alone). So the inner loop is tight, but most of the time goes elsewhere: filter-hit handling, table building, scheduling. If a profile shows that time is stalls rather than useful work, removing the bottleneck could be worth more than any change to the algorithm.

## Open

1. **Profile the paper's kernel on an RTX 4090** (Nsight Compute): time split between the probe loop, hit handling (`flush_hits14`) and table building. This decides the next two items.
2. **k = 13**: tested and failed (2026-12-21), so probes take at least about 64% of GPU time. The mirror option, bigger blocks with narrower amortization, only pays if probes take more than about 80%.
3. **A different framework**, for example a third meet-in-the-middle layer. No concrete design yet.

## What a proof could and couldn't say

- **Can't:** "no algorithm beats this". That would be a one-way-function result.
- **Could, with work:** "for blocks built from the top k bits of b, the right branch collapses by at most about 16x on average", from the carry structure. The paper's 15.32x would then be optimal *in that class*, but other frameworks would remain open.

## A 20th check

Task P2-08, tested on CPU 2026-12-22 (`p2/experiments/`).

The left table is shared by the 64 bases i6 = b[31..36]. Changing i6 moves only bits 35-40 of the factored sum, so d[0..57] stay fixed, d[58] flips with i6's low bit, and d[59..63] are unknown. Fixing b[31] (a 5-bit i6) moves the window up one bit: d[0..58] fixed, d[59] flips with the low varying bit, d[60..63] unknown.

- Exact test over 2,000,000 random bases: 0 exceptions for both claims. The same holds for block sizes k = 13, 14, 15 and 16, which also settles the prerequisite of P2-10.
- The solver's own elimination on 20,000 random instances: 19 primary forms with the 6-bit i6, 20 with the 5-bit i6, every time.

So a 5-bit i6 gives 20 checks for twice the left-table builds. The catch is memory. An exact 2^20-bit filter is 128 KB, and the rest of the probe kernel's layout is 35,840 B, so a block needs 166,912 B:

| GPU | Max shared memory per block | 20-check filter fits? |
| --- | --- | --- |
| RTX 30xx (sm_86), RTX 40xx (sm_89) | 99 KB | No |
| RTX 50xx (sm_120) | at most 128 KB per SM | No |
| A100 (sm_80) | 163 KB = 166,912 B | Yes, with 0 bytes spare |
| H100 (sm_90), B200 (sm_100) | 227 KB | Yes |

On a datacenter GPU the probe loop is unchanged (one lookup), filter hits halve and left-table building doubles. With time shares p (probes), h (hits), t (table building), the speedup is 1/(p + h/2 + 2t): about 1.03-1.12x for p = 0.64-0.8 and t around 5%. The profile (P2-01) would pin this down.

On a 99 KB card a hashed or Bloom-style 20-bit filter in 64 KB is possible (two lookups cut hits to about 0.64x), but it adds instructions to every probe, and P2-02 showed probes are at least ~64% of the time, so it loses.

## A third meet-in-the-middle layer

Task P2-09, tested on CPU 2026-12-22.

In the solver's coordinates a block's right-branch values are B = R0 + rho·M1 + (j << 20)·M1, where rho is the 4-bit row slice and j the 10-bit mid slice. B itself is additive in rho and j, so a third layer would work if the probe key (the linear checks on D[0..22]) were too: then the left table could be bucketed by the row part and each block would only read its matching bucket.

It isn't. For any linear form to split as g(rho) xor h(j), it must vanish on every mixed difference K(r,j) ^ K(r',j) ^ K(r,j') ^ K(r',j'). Over 300 random blocks those differences span all 23 dimensions of D[0..22] every time (also with only 32 or 8 values of j), so no linear check separates. No form is even affine in the mid bits alone (200 blocks, rank 23). Per bit, only D[0..2] are biased (57-65% of mixed differences vanish); from D[4] up they are 50/50. The xorshift by 27 and the multiply by M2 mix the two parts completely.

Side measurement: 1,106 distinct probes per block over 400 blocks (14.8x collapse; the paper's exact figure is 1,069.3), with about 13 distinct probes among the 16 rows of each mid. So the rows do not cancel per mid; the collapse comes from different (row, mid) pairs landing on the same B[0..49].

This closes the row/mid split. A third layer built on different coordinates is still open.
