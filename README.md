# Xoroshiro128 · Problem 1 board

An open board for draft Minecraft@Home **Bounty Problem 1**: given a decoration seed and its chunk coordinates, find every Minecraft 1.18+ world seed that produces it, faster than the 2^59 brute force.

Site: https://gamer6969795.github.io/Xoroshiro128/

## Layout

| Path | What it is |
| --- | --- |
| `index.html`, `app.js`, `style.css` | The site. Renders `data/branches.json` and `data/results.json`. |
| `data/branches.json` | Every method branch: status, expected gain, details, evidence. Edit this to add or update branches. |
| `data/results.json` | The scoreboard. Written by the workflows; don't edit by hand. |
| `harness/` | `p1.h` (the interface), `common.h` (exact forward map), `harness.c` (checker and benchmark), `run.py` (runner). |
| `methods/<name>/method.c` | One method each. `baseline` is the CPU port of the bounty's kernel; `coord-bits` is P1-01. |
| `research/` | Dead ends with evidence, and working notes. |

## Submitting a method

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
