#!/usr/bin/env python3
"""The repro's scores, counted as ../verdict.py counts them: main and held-out first attempt (after repair) per pass,
and the pass-to-pass discordance on the main suites' first attempts. Held-out suites give totals only.

    python3 training/training_runs/i6a-desktop32-gemma4-12b-v3-q8/repro/scores.py OUT_DIR [PASS ...]
"""
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
import verdict  # noqa: E402

adb = verdict.adb


def score(out: pathlib.Path, name: str) -> dict:
    res = {"main": [0, 0, 0], "held": [0, 0, 0], "per_task": {}, "infra": 0}
    for suite in verdict.MAIN + verdict.HELD:
        rep = verdict.read_report(out / name / f"tuned__{suite}.json")
        cases = [c for d in rep["destinations"] for v in d.get("variants") or [] for c in v.get("results") or []]
        res["infra"] += sum(1 for c in cases if c.get("infra_failed") or adb.case_is_infra_failed(c))
        part = res["held" if suite in verdict.HELD else "main"]
        for c in cases:
            first = adb.classify_attempt(adb.first_attempt_of(c)) == "pass"
            part[0] += 1
            part[1] += first
            part[2] += first or bool(c.get("resolved_after_repair"))
            if suite in verdict.MAIN:
                res["per_task"][c["task_id"]] = first
    return res


def main() -> int:
    out = pathlib.Path(sys.argv[1])
    passes = sys.argv[2:] or ["r0", "r1", "r2"]
    got = {p: score(out, p) for p in passes}
    print("| pass | main first (after repair), of 73 | held-out first (after repair), of 53 | all, of 126 | infra |")
    print("|---|---|---|---|---|")
    for p, r in got.items():
        m, h = r["main"], r["held"]
        print(f"| {p} | {m[1]} ({m[2]}) | {h[1]} ({h[2]}) | {m[1] + h[1]} ({m[2] + h[2]}) | {r['infra']} |")
    base = got[passes[0]]["per_task"]
    for p in passes[1:]:
        other = got[p]["per_task"]
        print(f"\n{passes[0]} against {p}: {sum(1 for t in base if base[t] != other.get(t))} of {len(base)} main-suite "
              f"first attempts differ")
    return 0


if __name__ == "__main__":
    sys.exit(main())
