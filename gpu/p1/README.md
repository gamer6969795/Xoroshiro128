# Problem 1 GPU benchmark

Times the bounty baseline (5 fixed low bits), P1-01 coordinate bits and P1-04 top-window on the same GPU, with equal candidate counts for P1-01 and P1-04.
Self-contained: does not need pseudogravity/xoroshiro (its `bounties/` folder was deleted upstream on 2026-12-21).

| File | What it is |
|---|---|
| `p1_core.cuh` | Shared math: xSetSeed, Xoroshiro128++, decoration seed, the 32-bit filter, fixed-bit rules |
| `bench.cu` | GPU benchmark |
| `test_core.cpp` | CPU check of `p1_core.cuh` against the reference formula (no GPU needed) |

## Colab or Kaggle (free T4)

Turn on the GPU first (Colab: Runtime → Change runtime type → T4 GPU; Kaggle: Settings → Accelerator → GPU T4 x2, phone-verified account). Then paste into one cell:

```
!git clone -q https://github.com/gamer6969795/Xoroshiro128
%cd Xoroshiro128/gpu/p1
!g++ -O2 -o test_core test_core.cpp && ./test_core
!nvcc -O3 -arch=sm_75 -o bench bench.cu && ./bench
```

On an RTX 4090 use `-arch=sm_89`; on an RTX 5090 use `-arch=sm_120`.

## What you should see

All three lines must list `found: 123456789012` (the planted world seed). If either doesn't, the result is invalid.
The default chunk is (12, -40), where coordinate bits fix 7 low bits instead of 5, so the expected speedup is about 4×.

Other cases: `./bench <log2_range> <decorationSeed> <chunkX> <chunkZ>` (decoration seed may be negative, as printed by `worldtodecoration`).

## Reading the numbers

- A per-chunk speedup is not the bounty score. Averaged over random chunk coordinates the trick gives about 1.15× (odd coordinates gain nothing).
- A T4 is an older card. Use it for correctness and rough ratios; bounty claims need an RTX 4090.

## P1-05 sweep: is the kernel compute-bound?

```
!nvcc -O3 -arch=sm_75 -o sweep sweep.cu && ./sweep
```

Every row searches the same 2^31 candidates and must say `found`. If all rows are within a few % of each other, launch shape and loop structure don't matter, and only cutting instructions per candidate can speed up Problem 1.

## P1-19 combined kernel test

```
!nvcc -O3 -arch=sm_75 -o combo combo.cu && ./combo
```

Compares grid-stride (A), P1-05 runs (B), P1-04 top-window (T) and a lean top-window (L) on identical work. Every row must say `found`; the last row repeats the first to show timing drift.

## Everything together (end-to-end)

```
!nvcc -O3 -arch=sm_75 -o final final.cu && ./final
```

Combined solver = P1-01 coordinate bits + P1-04 lean top-window + P1-05 runs (k > 14 falls back to runs). One row per kind of chunk (j = shared factors of 2 in the coordinates); each row times baseline and combined on the same fraction of their search spaces and must say `found`. The last line averages over random chunks the way a bounty test set of random coordinates would, and gives the score.

## Tuning the combined kernel

```
!nvcc -O3 -arch=sm_75 -o tune tune.cu && ./tune
```

Register cap, unroll depth, run length and block size for the combined kernel. The `regs` column is what your compiler actually chose. Every row must say `found`; the last row repeats the first as a drift check.
