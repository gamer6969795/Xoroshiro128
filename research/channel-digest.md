# Digest of the minecraft@home #xoroshiro-reversal channel (2025-03 to 2026-12-20)

Distilled from a 360 KB consolidated record of the full channel export (~6,600 messages, ~88 attachments). It is kept to what helps future work on this board: definitions, best known results, dead ends (so they aren't rediscovered), and pitfalls. Labels: **known** = demonstrated or measured in the channel, **dead** = tried and failed, **open** = unresolved.

## Definitions and constants

```
GOLDEN = 0x9e3779b97f4a7c15   SILVER = 0x6a09e667f3bcc909
M1 = 0xbf58476d1ce4e5b9       M2 = 0x94d049bb133111eb     (Stafford mix13)
mix64(x) = x^=x>>30; x*=M1; x^=x>>27; x*=M2; x^=x>>31
xSetSeed(s): l = s ^ SILVER; h = l + GOLDEN; lo = mix64(l); hi = mix64(h)   ((0,0) replaced by (GOLDEN, SILVER))
next():  out = rotl(lo+hi,17) + lo; t = hi^lo; lo = rotl(lo,49) ^ t ^ (t<<21); hi = rotl(t,28)
inverse mix: x = (x^x>>31^x>>62)*invM2; x = (x^x>>27^x>>54)*invM1; x ^= x>>30^x>>60
   invM1 = 10871156337175269513, invM2 = 3573116690164977347   (checked: M·inv ≡ 1, unmix(mix(x)) = x)
```

- Decimal forms seen in the log: SILVER = 7640891576956012809, GOLDEN = 11400714819323198485, M1 = 13787848793156543929, M2 = 10723151780598845931.
- The JDK's `jdk.internal.random.Xoroshiro128PlusPlus` is the same code (link it instead of Minecraft source).
- **nextLongJ** (decoration seeding) = two outputs, top 32 bits of each: `((long)(a>>32) << 32) + (int)(b>>32)`. It is **+ with a sign-extended low word, not OR**. This bug has been made at least twice.
- nextInt(n) uses the **low** 32 bits ((low32 * n) >> 32, rare re-roll); nextFloat/nextDouble use the **high** bits; nextBoolean uses the lowest bit. nextInt(256) == (u32)next() >> 24.
  - **Correction (26.3 source, 2026-12-24):** that holds only for a bare XoroshiroRandomSource (noise, aquifers, ore veins, bedrock, loot). Inside a WorldgenRandom (decoration and feature placement) every call goes through next(bits) = top bits of the output: nextInt(n) uses the top 31 bits (Java's algorithm), nextBoolean the top bit, nextFloat the top 24. See research/minecraft-rng-map.md.
- Decoration seed = `(a*16*cx + b*16*cz) ^ ws` with a, b = nextLongJ()|1 after xSetSeed(ws). Population seed at (0,0) is the world seed.
- One 64-bit output has exactly 2^64 preimage states (hi = rotl(out - lo, 47) - lo). From (out, hi) there are 0-3 valid lo (inv17.c; depends on (out+hi) mod 3).
- State advance is GF(2)-linear (128x128 matrix); skips use the matrix power. The fastest GPU skip found: lookup tables over 9-bit chunks (8x9 + 3x10 bits, +16% over 13x8). On FPGA use Vigna's jump loop or a 2 KiB matrix; on FPGA the Stafford multiplies dominate area (616 LUTs each vs ~920 for a whole skip), the opposite of GPU.

## Problem 2 (xSetSeed under 64 linear constraints)

Statement: given a 128x64 GF(2) matrix and 64-bit target, find all 64-bit s with [lo|hi](xSetSeed(s)) * M = t. Intended use: linear constraints are the only kind preserved across state advances, so a solver would crack xoroshiro from ~64 bits of knowledge instead of 128.

**Known**
- Baseline throughput history: 80 GSPS (3090) → 290 (5090) → 580 (5090, iterate over the first mix's output so half the matrix product is reused) → 1100 GSPS (5090, unmix-free). Rough reference: full 2^64 on one 5090 at 290 GSPS ≈ 2 years.
- xsetseed-research MITM: 14.88x over baseline, 5187 GSPS normalised on a 4090. Key insight as posted: two 18-bit zero gaps in kGolden act as carry firewalls, and absorbing the 4-bit wrap offset collapses left-table phases 256 → 22, so everything fits in SMEM/L2. The attachment writeup (msg 7293) describes it as 2^52 blocks of 4096 seeds, x(j) = x0 ^ L30⁻¹(j<<52), right branch collapsing to 381.22 classes on average (10.744x fewer evaluations), 18 exact linear equations after eliminating 46 unknown bits, 32 KB SMEM bitset, ~15x.
- **Corank trick** (agent swarm, corank.c): if the constraint rows restricted to hi have rank 64-d, d combinations cancel hi and leave d equations on lo alone; enumerate that 2^(64-d) subspace, invert mix64, check. Gain ≈ d-1 bits. On random instances d = 0 (8%), 1 (66%), 2 (24%), 3 (1%): about 0-1.5 bits, from the random matrix, not from splitmix.
- Exact differential invariants of xSetSeed (2026-05): flipping {1<<29|1<<59}, {1|1<<30|1<<60}, …, {1<<3|1<<33|1<<63} in L1 preserves the LSB parity of the next output under listed conditions; L2 then differs by exactly ±2^63, and L3/H3 can be updated by one addition (5543615925053292544 or 12903128148656259072) instead of 4 multiplies. Exact linearities ≠ exact differentials, which is why earlier linear-bias searches found nothing. Utility **open**.
- |{s ^ (s + GOLDEN)}| over all s is just under 2^35.6 (carry-sequence recurrence: if G_i then B += A else A += B). Use **open**.
- Ops: at the Problem-2 bounty, the setter's own verdict (2026-12-20) is that a general solution looks "completely impenetrable"; the channel is pivoting to filters for specific problems. Draft bounty launch is doubtful.

**Dead** (200-agent survey, 2026-10-21, 0 bits saved): top-bit guessing; elimination onto low-bit windows (every bit from position 7 up depends on all 64 inputs); only 14 output bits depend on fewer than 64 inputs (still 56-63); algebraic degree 62-63 for every constraint; cube attacks; polynomial/Gröbner solvers; 32-bit half splits; neutral bits only in the lowest 4-6 bits of each word; Hensel lifting (shifts pull ~114 bits around the a → a+G cycle); two-list MITM on lo→hi (full degree, avalanche). Common wall: right shifts by 30 and 27 reach 57 bits down while carries spread up. Also dead: 1-bit avalanche statistics (prob.cpp, 1M samples: noise), polynomial model with degree caps, FFT/complex-domain attack (the "spike" was an artifact of slicing that dropped the right shifts), restricting seed popcount, the xSetSeed half-intersection with 12-eye bits (empty).

## Problem 1 (decoration seed + coords → world seed)

**Known**
- Baseline: decorationreverse.cu, 2^59 (fixes 5 low bits; 60 → 59 was a 2-line change in 2025-08).
- Coordinates sharing a factor 2^r save r bits (r ≥ 4 from the 16-block grid). Only situational for arbitrary chunks; average ~20%. Proved in Lean. A "1.2x" PDF submission was this and was rejected as known.
- Two population seeds at (X,Z) and (2X,2Z) (or any pair collinear with the origin) give the world seed instantly (S cancels). Three decoration seeds with known relative positions also solve it. Neither helps, because no method exists to obtain a population seed in 1.18+.
- 2^59-1 "black-box" bound (mod-4 invariant of the multipliers rules out one world per observation): a curiosity, not an algorithm.
- z = 0 variant (k = a*x ^ w with lower 48 bits of a treated as known): z3 solves it but may just be a 16-bit brute force. **open**

**Dead**: lifting to ℝ or ℂ (modular add / 32-bit clipping mix too well); cube splitting + UNSAT; adjacency algebra o2 - o1 + 2(o1&s) - 2(o2&s) = 16n (no way back from n to s); joint lattices for two targets (the equations are independent); LPN on nextFloat/nextInt observations (noise 1/3, structured; analysis says no practical LPN method); rainbow-table "precompute 2^64" ideas.

## Core inversion: two consecutive nextLongs → state ("from2nextlongs")

**Known**
- Standard: guess 40 bits; ~700-900 XOR/carry bit-ops derive the rest; expect 2-3 valid states. Found by the "minvars" optimiser (minimum variable set closed under GF(2) span + carry inference rules). Code: pseudogravity/xoroshiro from2nextlongs.cu (lines 188-787), minvars-boinc/optimizer.cpp.
- Fastest implementations: xoro_brute / pipeline (hierarchical: 28 + 6 + 6 guessed bits, 64 candidates packed per word with contradiction masks; full search in ~50 s on 8 threads); xoro_fast (AVX-512/CUDA, sub-second, explores only ~2^34-2^35 leaves after filtering). Cheaper inner step: guess 40 lo bits and compute hi = rotl(o1 - lo, 47) - lo (~15%).
- Bounds: conditional-entropy BOINC floor ~37-38 bits (statistical); tetrahedron/adder-exclusion argument proves a 2^37.11 guess count exists (148,465,778,688), but it seems equivalent to what multistage filters already do. Lean: 45-bit contiguous lo prefix is necessary and sufficient (44 has collisions); SufficientBit 42/2 proved, 40/2 SAT, 40/3 probably UNSAT.
- Variants: 3 nextDoubles 41 bits; 2 nextDoubles ~47 bits; bedrock (top 17 hi bits unknown) 43 bits.
- nextInt(16) stream: xorolin.c recovers the state from ~10k outputs by cubic linearisation (any known call indices). Bits 17-18 of each output: a quadratic identity (x+y)(x+z) + x + a1 + b1 + a18 + (1+o17)(x+y+z) + o18 = 0 recovers the state from 8256 calls (1700 with guessing).
- Minimum-guess claims need a cost model: with no bound on the circuit, a lookup table gives 0 guess bits.

**Dead**: lattice/linear "x + 2^64 k = floor((2^17+2^-47+1) l) + …" (collapses to 2^64); rewriting addition as XOR/AND (explodes); MQ solvers / F4 / ElimLin; ILP/MaxSAT for fewer than 40 (instances too big, never reached 40); 1-bit-swap annealing for 39 (none found; islands may need 2-bit moves); LLM one-shot "breakthroughs" (engineering speedups only).

## Practical pitfalls

- z3: `>>` is signed; use LShR. Expand rotates with rotate_left, not shl/lshr. kissat beats z3/STP/ParaFROST on these CNFs; kissat timed out on 12 raw consecutive nextLongs.
- Decompilers (jadx) drop int/long casts in getSeed-style code; use Vineflower.
- CUDA `uint4` is not a 128-bit integer; use `__int128`. Copying skip tables to shared memory was slower than leaving them in L1.
- Bloom filters for 12-eye work were a wash on a 5090 (-24%) and a win on a 3070 (+29%).
- Anthropic's "cryptanalysis" safeguard reportedly flags brainstorming on this material (2026-12).

## Pointers

- pseudogravity/xoroshiro (from2nextlongs.cu, minvars-boinc, bounties/problem1 and problem2), someone12469/seed-cracking (xsinv.cpp, bedrockcrack), nguyenhoangan-monkey/minecraft (Lean), DutChen18/xrsr (skip.cu, xrsr.c inverse), Vigna's ScrambledLinear paper.
- Open organisational asks from the channel: a "what has been tried" page, a flowchart of every xoroshiro use in Minecraft, better pins. This board is the planned tracker.
