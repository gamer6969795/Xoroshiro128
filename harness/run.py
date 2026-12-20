#!/usr/bin/env python3
"""
Check and score Problem 1 methods.

    python3 harness/run.py METHOD [METHOD ...]      # e.g. coord-bits
    python3 harness/run.py --all                    # every folder in methods/
    python3 harness/run.py --all --record           # also update data/results.json

For each method: compile harness + method, run the correctness check, then benchmark it
against the baseline on the same machine. Score = 59 + log2(T_method / T_baseline), the
bounty's formula, using projected single-core CPU time. Writes a Markdown summary to
$GITHUB_STEP_SUMMARY (or stdout) and results to data/results.json with --record.
"""
import datetime, json, math, os, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BUILD = os.path.join(ROOT, "build")
BENCH_ROUNDS = 3


def build(method):
    os.makedirs(BUILD, exist_ok=True)
    exe = os.path.join(BUILD, "h_" + method)
    src = os.path.join(ROOT, "methods", method, "method.c")
    if not os.path.exists(src):
        raise SystemExit(f"methods/{method}/method.c not found")
    cmd = ["gcc", "-O3", "-march=native", "-std=c11", "-D_POSIX_C_SOURCE=199309L",
           "-o", exe, os.path.join(ROOT, "harness", "harness.c"), src, "-lm"]
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode:
        return None, r.stderr[-2000:]
    return exe, ""


def run_json(exe, *args, timeout=600):
    r = subprocess.run([exe, *args], capture_output=True, text=True, timeout=timeout)
    try:
        return json.loads(r.stdout.strip().splitlines()[-1])
    except Exception:
        return {"ok": False, "error": (r.stdout + r.stderr)[-500:] or f"exit code {r.returncode}"}


def bench(exe):
    # best of several rounds to reduce noise from shared CI machines
    vals = [run_json(exe, "bench")["projected_core_seconds"] for _ in range(BENCH_ROUNDS)]
    return min(vals)


def evaluate(method, base_exe, base_t):
    exe, err = build(method)
    if not exe:
        return {"method": method, "status": "build failed", "error": err}
    chk = run_json(exe, "check", "300")
    if not chk.get("ok"):
        return {"method": method, "status": "incorrect", "error": chk.get("error", "unknown")}
    if method == "baseline":
        return {"method": method, "name": chk.get("method", method), "status": "correct",
                "projected_core_seconds": base_t, "baseline_core_seconds": base_t,
                "speedup": 1.0, "score": 59.0}
    t = bench(exe)
    base_t = min(base_t, bench(base_exe))  # re-measure baseline after, keep the best
    score = 59 + math.log2(t / base_t)
    return {"method": method, "name": chk.get("method", method), "status": "correct",
            "projected_core_seconds": t, "baseline_core_seconds": base_t,
            "speedup": base_t / t, "score": round(score, 3)}


def main():
    args = sys.argv[1:]
    record = "--record" in args
    args = [a for a in args if a != "--record"]
    if "--all" in args:
        methods = sorted(d for d in os.listdir(os.path.join(ROOT, "methods"))
                         if os.path.isfile(os.path.join(ROOT, "methods", d, "method.c")))
    else:
        methods = args
    if not methods:
        raise SystemExit(__doc__)
    base_exe, err = build("baseline")
    if not base_exe:
        raise SystemExit("baseline failed to build:\n" + err)
    base_t = bench(base_exe)
    results = [evaluate(m, base_exe, base_t) for m in methods]

    lines = ["| Method | Status | Speedup vs baseline (CPU) | Score (lower is better) |",
             "| --- | --- | --- | --- |"]
    for r in results:
        if r["status"] == "correct":
            lines.append(f"| `{r['method']}` | correct | {r['speedup']:.3f}x | {r['score']:.3f} |")
        else:
            lines.append(f"| `{r['method']}` | **{r['status']}** | - | - |")
    for r in results:
        if r["status"] != "correct":
            lines.append(f"\n`{r['method']}`: {r['error']}")
    summary = "\n".join(lines)
    out = os.environ.get("GITHUB_STEP_SUMMARY")
    if out:
        with open(out, "a") as f:
            f.write("## Problem 1 harness\n\n" + summary + "\n")
    print(summary)
    with open(os.path.join(BUILD, "summary.md"), "w") as f:
        f.write(summary + "\n")

    if record:
        path = os.path.join(ROOT, "data", "results.json")
        data = json.load(open(path)) if os.path.exists(path) else {"results": []}
        stamp = datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%d")
        keep = {r["method"]: r for r in data["results"]}
        for r in results:
            if r["status"] == "correct":
                r["date"] = stamp
                keep[r["method"]] = r
        data["results"] = sorted(keep.values(), key=lambda r: r["score"])
        json.dump(data, open(path, "w"), indent=2)
    sys.exit(0 if all(r["status"] == "correct" for r in results) else 1)


if __name__ == "__main__":
    main()
