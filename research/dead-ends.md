# Dead ends for Problem 1 (and why)

Approaches that were tried and don't beat brute force, with the evidence. Before spending GPU time on an idea, check whether it reduces to one of these.

All scaled experiments use the real functions with n-bit words: shifts scaled proportionally (30, 27, 31 and 17, 49, 21, 28 times n/64), constants truncated to n bits and forced odd. At n = 64 the models are exactly Minecraft's functions (checked against an independent implementation and cubiomes).

## More low bits

**Claim.** Beyond the 5 + j bits of [P1-01](https://gamer6969795.github.io/Xoroshiro128/#P1-01), no further low bit of the world seed is determined by the decoration seed.

**Why.** Bit 5 + j of a*X + b*Z depends on bit 1 of a or b, which is bit 33 of the 2nd or 4th Xoroshiro output. That bit is balanced over seeds.

**Evidence.** Over 40,000 random seeds at each of (5, 7), (3, 8), (12, 20) and (0, 9), the next seed bit matched the same bit of D 49.9%, 50.2%, 49.8% and 49.8% of the time; the largest deviation was 1.01 standard errors.

## Chaining

**Claim.** Problem 2's trick (order seeds so one seed's `hi` mixer is the next seed's `lo` mixer) can't be combined with the low-bit filter.

**Why.** The chain steps the mixer input t to t + golden. Golden's low 5 bits are 10101, so the step always changes t's low 5 bits, and the next seed in the chain never has the fixed low bits. Every candidate needs two fresh mixer calls.

## SAT

CryptoMiniSat with native XOR clauses on scaled Problem 1, enumerating all solutions (median of 6 instances, every answer checked against brute force):

| n | 12 | 14 | 16 | 18 | 20 | 22 |
| --- | --- | --- | --- | --- | --- | --- |
| seconds | 0.05 | 0.14 | 0.59 | 1.9 | 9.2 | 37 |

That's about 2^0.95 per bit, the same growth as brute force (which also gets the 5-bit filter for free). Scaled Problem 2 is worse: 0.10 s at n = 12 to 90 s at n = 20, about 2^1.2 per bit.

## Guess-and-propagate

The approach behind `xoro_brute.cpp` (guess internal bits, propagate linear and adder constraints, prune contradictions), rebuilt as a solver that keeps all linear relations in reduced form and branches on a XOR b for the cheapest unresolved adder carry.

Calibration on state-from-two-outputs (what xoro_brute solves): search nodes grow about 2^0.71 per bit (88 nodes at n = 12, ~32,000 at n = 24), extrapolating to about 2^43 at 64 bits, close to xoro_brute's ~2^40. So the solver captures that technique.

On scaled Problem 2 (median of 4 instances, all checked against brute force):

| n | 8 | 10 | 12 | 14 |
| --- | --- | --- | --- | --- |
| search nodes | ~130 | 1,023 | ~2,880 | ~24,480 |
| brute force 2^n | 256 | 1,024 | 4,096 | 16,384 |

About 2^1.27 per bit, worse than brute force. Every 10-bit instance took exactly 1,023 = 2^10 - 1 nodes: a complete binary tree with no pruning.

**Why.** Apart from the final xorshift (linear, folded into the constraints), only 12 of the 128 mixer output bits depend on fewer than all 64 seed bits, and the best still depends on 56. In 200 random constraint matrices, no nonzero combination of the 64 constraints avoids the 116 full-support bits. So no constraint can be checked until the whole seed is fixed, whatever the guess order.

## Making a proof of impossibility

Not possible with current mathematics: "no algorithm beats brute force on this fixed 64-bit function" would be a one-way-function statement, which would imply P != NP, and the bounty is a single finite instance anyway. The results above instead rule out specific families of attacks.
