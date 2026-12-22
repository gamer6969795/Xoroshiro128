# Problem 2 on Colab

[Open in Colab](https://colab.research.google.com/github/gamer6969795/Xoroshiro128/blob/main/p2/gpu/colab/p2_colab.ipynb)

Measures, on whatever GPU Colab gives you:

1. **Baseline:** Weyl-order brute force (`baseline_kernel.cu`, one mixer call per seed) over 2^40 seeds, checking it finds a planted seed.
2. **xsetseed-research:** its quick test suite, recovery of the planted seed, and `--bench` over 32 chunks (2^47 seeds).
3. **Speedup and score** against that baseline, next to the RTX 4090 reference.
4. **P2-01 profile:** GPU time per kernel (`probe_wave`, `build_wave`, `verify_cands`) with nsys, or ncu if nsys isn't available.

Needs an L4 or A100 runtime (Colab Pro). The free T4 can only run the baseline: the solver's probe kernel needs 99 KB of shared memory per block.

The baseline here is a plain Weyl brute force, not the 4090 run's `PACK-16` kernel, so the speedup is comparable across GPUs only roughly.
