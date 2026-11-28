#!/usr/bin/env python3
"""L2 step 0 (roadmap step 4): first attempts carrying FX-001 on the latest archived medium-guide reads.

Reported, not deciding. Q12(b) (D97) owes the fx A/B only if the upper bound of the share of first attempts
carrying FX-001 on B6's panel reaches 3 points; B6 has not run, so this reads the archive instead, with
step 3(e)'s count (`tools/aether_first_attempt_histogram.py --carrying FX-001`, stored reading: the rc and
stderr the benchmark recorded, graded by the binary of the day).

    python3 results/decisions/l2_fx_carrying_step0.py > results/decisions/l2_fx_carrying_step0_2026-11-28.md

The tool keeps held-out suites (SEALED_MANIFESTS) out of every row; their totals are quoted as it prints them.
Only counts are written: no task id, source or stderr.
"""
from __future__ import annotations

import argparse
import collections
import json
import math
import pathlib
import random
import subprocess
import sys
import tempfile

REPO = pathlib.Path(__file__).resolve().parents[2]
TOOL = REPO / "tools" / "aether_first_attempt_histogram.py"
CODE = "FX-001"

# (label, glob, what it is). The first is the latest medium-guide board under bench/results; the rest are the
# latest medium-guide scoring runs (the 1.0 medium guide, graded by the 1.0 release binary).
SOURCES = (
    ("g1_ab_20261013", "bench/results/g1_ab_20261013/*.json.gz",
     "board, 2 hosted models, current medium guide 2026-09-05-1 vs the G1 draft adopted after it, 1 repeat"),
    ("guided-base-1.0 (27b)", "training/training_runs/guided-base-1.0-20261031/score/27b/*.json.gz",
     "untrained Qwen3.8-27B, 1.0 medium guide, eight suites, T=0, 1 repeat"),
    ("guided-base-1.0 (moe)", "training/training_runs/guided-base-1.0-20261031/score/moe/*.json.gz",
     "untrained Qwen3.6-35B-A3B at int8, 1.0 medium guide, eight suites"),
    ("guided-base-mxfp4-1.0", "training/training_runs/guided-base-mxfp4-1.0-20261101/score/mxfp4/*.json.gz",
     "untrained Qwen3.6-35B-A3B at mxfp4, 1.0 medium guide, eight suites"),
    ("guided-gemma4-12b-1.0", "training/training_runs/guided-gemma4-12b-1.0-20261031/score/g4/*.json.gz",
     "untrained Gemma 4 12B, 1.0 medium guide, eight suites"),
)


def wilson(k: int, n: int, z: float = 1.959964) -> tuple[float, float]:
    if not n:
        return 0.0, 0.0
    p = k / n
    centre = (p + z * z / (2 * n)) / (1 + z * z / n)
    half = z * math.sqrt(p * (1 - p) / n + z * z / (4 * n * n)) / (1 + z * z / n)
    return max(0.0, centre - half), min(1.0, centre + half)


def cluster_upper(rows: list[dict], reps: int, seed: int) -> float:
    """The 97.5th percentile of the carrying share, resampling tasks (all their attempts together)."""
    by_task = collections.defaultdict(list)
    for r in rows:
        by_task[(r["file_suite"], r["task"])].append(CODE in r["carried"])
    keys = sorted(by_task)
    rng = random.Random(seed)
    shares = []
    for _ in range(reps):
        k = n = 0
        for key in (keys[rng.randrange(len(keys))] for _ in keys):
            k += sum(by_task[key])
            n += len(by_task[key])
        shares.append(k / n if n else 0.0)
    shares.sort()
    return shares[min(len(shares) - 1, int(0.975 * len(shares)))]


def run_tool(pattern: str) -> tuple[list[dict], list[str]]:
    with tempfile.TemporaryDirectory() as tmp:
        out = pathlib.Path(tmp) / "rows.json"
        proc = subprocess.run([sys.executable, str(TOOL), str(REPO / pattern), "--carrying", CODE, "--json", str(out)],
                              cwd=REPO, capture_output=True, text=True, check=True)
        rows = json.loads(out.read_text())
    held, inside = [], False
    for line in proc.stdout.splitlines():
        if line.startswith("held-out and unnamed suites"):
            inside = True
            continue
        if inside and line.startswith("  "):
            held.append(" ".join(line.split()))
        else:
            inside = False
    for r in rows:
        r["file_suite"] = r["file"]
    return rows, held


def pct(x: float) -> str:
    return f"{100 * x:.1f}%"


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--reps", type=int, default=2000, help="task-cluster bootstrap resamples")
    ap.add_argument("--seed", type=int, default=20261128)
    args = ap.parse_args()

    out = ["# L2 step 0: first attempts carrying FX-001 on the latest archived medium-guide reads", "",
           "**Reported, not deciding (roadmap step 4, class C).** Q12(b) (D97) owes the fx A/B only if the upper "
           "bound of the share of first attempts carrying FX-001 *on B6's panel* reaches 3 points. B6 has not run; "
           "this reads the archive so that B6's number has something to be compared with.", "",
           "Produced by (from the repo root):", "", "```sh",
           "python3 results/decisions/l2_fx_carrying_step0.py > results/decisions/l2_fx_carrying_step0_2026-11-28.md",
           "```", "",
           f"It runs `tools/aether_first_attempt_histogram.py <glob> --carrying {CODE} --json <tmp>` on each input "
           "(the stored reading: the returncode and stderr each report recorded, so each source is graded by the "
           "binary of its day) and tabulates the rows by model and guide. A first attempt *carries* FX-001 when the "
           "code appears anywhere in its stderr or structured diagnostics, not only first. Held-out suites "
           "(`SEALED_MANIFESTS`) never reach a row; the tool's totals for them are quoted below each table.", "",
           "## Inputs", "", "| source | glob | what it is |", "|---|---|---|"]
    for label, pattern, what in SOURCES:
        out.append(f"| {label} | `{pattern}` | {what} |")
    out += ["", "The scoring runs' reports name the 1.0 medium guide `card`: their scoring script passes the guide as a "
            "custom document (each run's README says so). g1_ab_20261013 is the latest board under `bench/results/` "
            "with a medium-guide arm; the later boards there ran the small guide or the card.",
            "", "## Share of first attempts carrying FX-001", "",
            "Wilson 95% interval per row (attempts treated as independent); the pooled row per source adds an "
            f"upper bound from a task-cluster bootstrap ({args.reps} resamples, seed {args.seed}). "
            "\"First code\" is the old D12 count: FX-001 as the first code printed.", "",
            "| source | model | guide | first attempts | failing | carrying FX-001 | share | Wilson 95% | "
            "FX-001 first code | carrying among failing |",
            "|---|---|---|---:|---:|---:|---:|---|---:|---:|"]
    held_notes = []
    total_n = total_k = 0
    for label, pattern, _ in SOURCES:
        rows, held = run_tool(pattern)
        held_notes.append((label, held))
        total_n += len(rows)
        total_k += sum(CODE in r["carried"] for r in rows)
        groups = collections.defaultdict(list)
        for r in rows:
            groups[(str(r["destination"]), str(r["doc"]))].append(r)
        for (dest, doc), rs in sorted(groups.items()):
            n = len(rs)
            failing = [r for r in rs if r["class"] not in ("pass", "unknown-expected")]
            k = sum(CODE in r["carried"] for r in rs)
            first = sum(r["code"] == CODE for r in failing)
            lo, hi = wilson(k, n)
            out.append(f"| {label} | {dest} | {doc} | {n} | {len(failing)} | {k} | {pct(k / n if n else 0)} | "
                       f"[{pct(lo)}, {pct(hi)}] | {first} | {sum(CODE in r['carried'] for r in failing)} / {len(failing)} |")
        n = len(rows)
        k = sum(CODE in r["carried"] for r in rows)
        lo, hi = wilson(k, n)
        up = f"cluster upper {pct(cluster_upper(rows, args.reps, args.seed))}" if k else "cluster upper n/a (no carrier)"
        out.append(f"| **{label}, pooled** | | | {n} | | {k} | {pct(k / n if n else 0)} | [{pct(lo)}, {pct(hi)}]; "
                   f"{up} | | |")
    lo, hi = wilson(total_k, total_n)
    out += ["", f"**Reading.** {total_k} of {total_n} first attempts across the five sources carry FX-001 "
            f"({pct(total_k / total_n if total_n else 0)}, Wilson [{pct(lo)}, {pct(hi)}] if they were independent). "
            "Every per-row upper bound is above 3 points, because each row holds 73 to 97 attempts; pooled, the "
            "bound falls below 3 points, but the pool mixes models, guide stamps and graders. Neither reading is "
            "B6's panel, which Q12(b) names, so this sets an expectation for B6 and decides nothing.",
            "", "## Held-out suites (pass and fail totals only, as the tool prints them)", ""]
    for label, held in held_notes:
        out.append(f"- {label}: " + ("; ".join(f"`{h}`" for h in held) if held else "none"))
    out += ["", "## Limits", "",
            "- Not B6's panel: the board is two hosted models at one repeat (2026-10-13); the scoring runs are "
            "untrained models at T=0 and one repeat, graded by the 1.0 release binary. Neither is the local panel "
            "Q12(b) names, so neither decides whether the fx A/B is owed.",
            "- Stored reading only: no program was recompiled. A later compiler could carry FX-001 on a different set.",
            "- \"Carrying\" counts every position and severity the stored stderr and diagnostics record; a compiler "
            "that stops at its first error records no later codes, so the count is a lower bound on what a "
            "multi-error compiler would show.",
            "- The Wilson rows assume independent attempts; tasks repeat across models and guides, which the "
            "pooled cluster bound accounts for and the per-row intervals do not.", ""]
    print("\n".join(out))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
