# Working notes

## Top window

Sketch for [P1-04](https://gamer6969795.github.io/Xoroshiro128/#P1-04): making the `lo` mixer nearly free.

Write the mixer input as t (= seed XOR silver) and u = t ^ (t >> 30). Enumerate candidates by varying only u bits 64-m .. 59 (m <= 27), keeping u bits 60-63 fixed. Then:

1. t = u ^ (u >> 30) ^ (u >> 60) changes only in bits 64-m .. 59 and 34-m .. 29, so the low 5 bits of the seed stay fixed (needs 34 - m >= 5) and the method combines with P1-01.
2. w = u * A changes only by multiples of 2^(64-m): its top m bits are wt = (W0_top + j*A) mod 2^m, and its other bits are fixed.
3. v = w ^ (w >> 27) then differs from a fixed value only in two windows: bits 64-m .. 63 (equal to wt) and bits 37-m .. 36 (equal to c2 ^ wt, where c2 is fixed).
4. So y = v * B = K + ((wt * B) << (64-m)) + (((c2 ^ wt) * B) << (37-m)) mod 2^64, with K computed once per block. The first term needs only (wt * B) mod 2^m (one 32-bit multiply); the second needs the low 27 + m bits of a small product.

Estimated result: the `lo` mixer costs about 5 operations instead of about 20.

**Measured (methods/top-window):** correct on 300 planted seeds, but only 1.164x vs baseline against 1.139x for coord-bits alone on the CPU harness. The estimate above was too optimistic: the second term needs the low 47 bits of a 20-bit x 64-bit product, so the per-candidate cost on a GPU is about the same as a normal mixer call (~22 vs ~18 instructions). The `hi` mixer (input t + golden) still changes in most bits, because carries from the low window spread upward, so it needs a full evaluation.

The channel's original observation is the case m = 1: flipping seed bits {63, 33, 3} flips only bit 63 of w, and leaves the low 36 bits of y unchanged (checked on 100,000 inputs).

## Carry patterns

s XOR (s + golden) takes exactly A_63 + B_63 = 2^35.54 values (recurrence in the channel's message, verified). Given a pattern, the mixer inputs t and t + golden differ by a known XOR, and after the first xorshift so do u and u'. The multiplications are still nonlinear, so on its own this gives patterns x remaining bits = 2^64.
