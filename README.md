# Xoroshiro128 · seedfinding problem board

An open board for two draft Minecraft@Home bounties:

- **Problem 1** (`?p=p1`): given a decoration seed and its chunk coordinates, find every Minecraft 1.18+ world seed that produces it, faster than the 2^59 brute force.
- **Problem 2** (`?p=p2`): given 64 linear constraints on xSetSeed's 128 output bits, find every seed, faster than the current best (Sightem/xsetseed-research, about 16-18x).

Site: https://gamer6969795.github.io/Xoroshiro128/

## Layout

| Path | What it is |
| --- | --- |
| `index.html`, `app.js`, `style.css` | The site. `data/projects.json` defines the projects; each has its own branches and results file. |
| `data/p2/branches.json`, `data/p2/results.json` | Problem 2's branches and scoreboard. |
| `p2/harness/`, `p2/methods/<name>/method.c` | Problem 2's interface (`p2.h`), checker and methods. `baseline` is Weyl-order brute force. |
| `data/branches.json` | Every method branch: status, expected gain, details, evidence. Edit this to add or update branches. |
| `data/results.json` | The scoreboard. Written by the workflows; don't edit by hand. |
| `harness/` | `p1.h` (the interface), `common.h` (exact forward map), `harness.c` (checker and benchmark), `run.py` (runner). |
| `methods/<name>/method.c` | One method each. `baseline` is the CPU port of the bounty's kernel; `coord-bits` is P1-01. |
| `research/` | Dead ends with evidence, and working notes. |

## Submitting a method

Problem 1 methods go in `methods/<name>/` (interface `harness/p1.h`); Problem 2 methods go in `p2/methods/<name>/` (interface `p2/harness/p2.h`, test with `python3 harness/run.py --project p2 <name>`). The steps below use Problem 1 as the example.

1. Copy `methods/coord-bits/` to `methods/<your-name>/` and change it. Implement the five functions in `harness/p1.h`:
   - `p1_prepare` (per-instance setup), `p1_units_log2` (how many work units your search has),
   - `p1_locate` (which unit would find a given seed), `p1_search_unit` (search one unit), `p1_release`.
2. Run `python3 harness/run.py <your-name>` locally. It checks 300 planted seeds (every planted seed must be found in the unit `p1_locate` names, with no false positives) and benchmarks against the baseline.
3. Open a pull request that changes only files in `methods/<your-name>/`. If the check passes it is merged automatically and the scoreboard updates.

PRs that change anything else (the harness, the site, the baseline) are checked but left for the maintainer.

Score = 59 + log2(projected time / baseline projected time), the bounty's formula, using single-core CPU time on GitHub's runners averaged over 96 random chunks. The official bounty score uses GPUs, so CPU numbers are a correctness check and a rough guide.

## Repository settings this needs

- **Pages:** Settings → Pages → Deploy from branch → `main`, `/ (root)`.
- **Actions:** Settings → Actions → General → Workflow permissions → *Read and write permissions*.
- Branch protection on `main`, if any, must let `github-actions` merge.

## Security

Pull-request code runs only with a read-only token (`check.yml`). Merging and committing the scoreboard happen in separate jobs that never run submitted code with write access (`automerge.yml`, `record.yml`).
