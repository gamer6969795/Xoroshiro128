# GPU solvers for Problem 2

## xsetseed-research

The current best Problem 2 solver: about 16-18x over brute force on an RTX 4090 (projected bounty score about 59.8-60.0).

- **Author:** Sightem, https://github.com/Sightem/xsetseed-research
- **Copied from:** commit `02fd2f7` (2026-12-21), unchanged. MIT License, see `xsetseed-research/LICENSE`.
- **How it works:** see its README, and this board's summary in `research/xsetseed-near-optimality.md`.
- **Build:** `cd xsetseed-research && make` (needs an NVIDIA GPU; default `ARCH=sm_89`).

It is CUDA-only, so it isn't run by the CPU harness or listed under `p2/methods/`. Its scoreboard row is the author's reported GPU measurement. Tasks P2-01 to P2-09 on the board are all about improving it; put modified versions in a new folder here (for example `p2/gpu/<your-name>/`) with a benchmark log from a real GPU.
