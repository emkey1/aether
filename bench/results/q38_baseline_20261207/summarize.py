#!/usr/bin/env python3
"""Print every number in this directory's README from the packed reports.

    python3 bench/results/q38_baseline_20261207/summarize.py

U3 is scored on the first 200 tasks of the frozen fresh-task file, in file order
(the cap the owner set); the report holds 218 measured cases because two workers
finish out of order. The script checks its counts against the harness's own
summaries and against U3_capped200_summary.json, and exits 1 on a mismatch.
"""
from __future__ import annotations

import collections
import gzip
import json
import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[2]
SUITES = ["v2_pos", "hard_v2", "hard_nontoon", "cs", "frontier", "frontier_algo", "frontier_spec", "sealed_toon"]
UNITS = [("U1", "U1_nothink_none", "thinking off, no guide"),
         ("U2", "U2_nothink_medium", "thinking off, medium guide"),
         ("U4", "U4_thinkmed_medium", "thinking at medium effort, medium guide")]
FRESH = ROOT / "training/distill/fv3-20261105/tasks_frozen.json"
CAP = 200
problems: list[str] = []


def variant(path: pathlib.Path) -> dict:
    d = json.load(gzip.open(path))
    vs = d["destinations"][0]["variants"]
    if len(vs) != 1:
        problems.append(f"{path.name}: {len(vs)} variants")
    return vs[0]


def first(case: dict) -> dict:
    return (case.get("attempts") or [case])[0]


def first_code(case: dict) -> str:
    """What the first attempt failed with: its first coded error, else a short class."""
    run = first(case).get("run") or {}
    if not run:
        return "no program"
    for d in run.get("diagnostics") or []:
        if d.get("severity") == "error" and d.get("code"):
            return d["code"]
    if run.get("timed_out"):
        return "timeout"
    return "wrong output" if run.get("returncode") == run.get("expected_returncode", 0) else "uncoded error"


def count(cases: list[dict]) -> tuple[int, int, collections.Counter]:
    fa = sum(1 for c in cases if (first(c).get("run") or {}).get("exact_stdout_match"))
    fx = sum(1 for c in cases if (c.get("run") or {}).get("exact_stdout_match"))
    codes = collections.Counter(first_code(c) for c in cases
                                if not (first(c).get("run") or {}).get("exact_stdout_match"))
    return fa, fx, codes


def main() -> int:
    print("## Units on the 126 benchmark tasks (first try / after up to two repairs)\n")
    print("| suite | n | " + " | ".join(f"{u} first | {u} after" for u, _, _ in UNITS) + " |")
    print("|---|---|" + "---|---|" * len(UNITS))
    totals = {u: [0, 0] for u, _, _ in UNITS}
    n_total = 0
    codes_by_unit: dict[str, collections.Counter] = {u: collections.Counter() for u, _, _ in UNITS}
    for s in SUITES:
        row, n = [], None
        for u, stem, _ in UNITS:
            v = variant(HERE / f"{stem}__{s}.json.gz")
            cases = v["results"]
            n = n or len(cases)
            fa, fx, codes = count(cases)
            summ = v["summary"]
            if (fa, fx) != (summ["first_attempt_exact"], summ["final_exact"]):
                problems.append(f"{stem}__{s}: counted {fa}/{fx}, harness says "
                                f"{summ['first_attempt_exact']}/{summ['final_exact']}")
            if summ.get("infra_failed"):
                problems.append(f"{stem}__{s}: {summ['infra_failed']} infra failures")
            totals[u][0] += fa
            totals[u][1] += fx
            codes_by_unit[u].update(codes)
            row.append(f"{fa} | {fx}")
        n_total += n
        print(f"| {s} | {n} | " + " | ".join(row) + " |")
    print(f"| **all** | **{n_total}** | " + " | ".join(f"**{a}** | **{b}**" for a, b in totals.values()) + " |")
    print()
    for u, _, label in UNITS:
        a, b = totals[u]
        print(f"- {u} ({label}): {a}/{n_total} first try ({100*a/n_total:.1f}%), "
              f"{b}/{n_total} after repair ({100*b/n_total:.1f}%)")

    print("\n## U3: fresh tasks, thinking off, no guide, first try only\n")
    order = [t["id"] for t in json.load(open(FRESH))["tasks"]][:CAP]
    v = variant(HERE / "U3_nothink_none__fresh1026.json.gz")
    by_id = {c["task_id"]: c for c in v["results"]}
    missing = [t for t in order if t not in by_id]
    if missing:
        problems.append(f"U3: {len(missing)} of the first {CAP} tasks have no case")
    capped = [by_id[t] for t in order if t in by_id]
    fa, _, codes3 = count(capped)
    print(f"- first {CAP} tasks in file order: {fa}/{len(capped)} exact; "
          f"{len(v['results'])} cases measured in all, "
          f"{sum(1 for c in v['results'] if c.get('run', {}).get('exact_stdout_match'))} exact")
    ref = json.load(open(HERE / "U3_capped200_summary.json"))["summary"]
    if (ref["total_cases"], ref["first_attempt_exact"]) != (len(capped), fa):
        problems.append(f"U3: counted {len(capped)}/{fa}, capped summary says "
                        f"{ref['total_cases']}/{ref['first_attempt_exact']}")
    print(f"- first-try classes (harness, first {CAP}): "
          + ", ".join(f"{k} {n}" for k, n in ref["first_attempt_classes"].items() if n))

    print("\n## Diagnostic codes of failed first tries\n")
    for name, codes in [("U1", codes_by_unit["U1"]), (f"U3 (first {CAP})", codes3),
                        ("U2", codes_by_unit["U2"]), ("U4", codes_by_unit["U4"])]:
        total = sum(codes.values())
        top = ", ".join(f"{k} {n}" for k, n in codes.most_common(8))
        print(f"- {name}: {total} failed; {top}")

    if problems:
        print("\nPROBLEMS:\n" + "\n".join(f"- {p}" for p in problems))
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
