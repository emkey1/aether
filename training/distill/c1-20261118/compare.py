#!/usr/bin/env python3
"""The reading fixed in README.md: targeted minus control on fv3's 1,026 tasks, two seeds each. Run from the repo root.

Reads, beside this file, the one-session reports (README.md, amendment of 2026-11-25)
report__filter_{v3_c1s,v3_s42_c1s,c1,c1_s42}.json.gz (or filter_<tag>.json) and session_server_version.txt;
from ../fv3-20261105/, the baseline reports report__filter_{v2,v2_s42}.json.gz and the 2026-11-06 targeted reports
report__filter_{v3,v3_s42}.json.gz, which are reported, not deciding. Prints no task id or program.

Tasks listed in a batch's known_defects.json are left out of every count; `--with-defects` counts them, which gives
the figures recorded before 2026-12-09.
"""

from __future__ import annotations

import gzip
import json
import math
import pathlib
import random
import sys

sys.path.insert(0, "tools")
import aether_distill as distill  # noqa: E402

HERE = pathlib.Path(__file__).resolve().parent
FV3 = HERE.parent / "fv3-20261105"
# The targeted arm is read from its re-answer in the control session (amendment of 2026-11-25).
ARMS = {"baseline": ((FV3, "v2"), (FV3, "v2_s42")), "targeted": ((HERE, "v3_c1s"), (HERE, "v3_s42_c1s")),
        "control": ((HERE, "c1"), (HERE, "c1_s42"))}
# The 2026-11-06 answers of the same weights: reproduction only.
FIRST_ANSWERS = {"v3_c1s": (FV3, "v3"), "v3_s42_c1s": (FV3, "v3_s42")}
SESSION_VERSION = HERE / "session_server_version.txt"
TASKS = 1026
RESAMPLES = 10_000


def load(where: pathlib.Path, tag: str) -> dict:
    path = where / f"report__filter_{tag}.json.gz"
    if not path.exists():
        path = where / f"filter_{tag}.json"
    with (gzip.open(path, "rt") if path.suffix == ".gz" else open(path)) as handle:
        report = json.load(handle)
    return {r["task_id"]: r["attempts"][0] for r in report["destinations"][0]["variants"][0]["results"]}


def sign_test(a: int, b: int) -> float:
    n, k = a + b, min(a, b)
    return min(1.0, 2 * sum(math.comb(n, i) for i in range(k + 1)) / 2 ** n) if n else 1.0


def interval(diffs: list[float]) -> tuple[float, float, float]:
    rng = random.Random(42)
    n = len(diffs)
    means = sorted(sum(rng.choices(diffs, k=n)) / n for _ in range(RESAMPLES))
    return sum(diffs) / n, means[int(0.025 * RESAMPLES)], means[int(0.975 * RESAMPLES) - 1]


def seed_check(mean: float, pair_totals: list[int], seed_only: tuple[float, float, float]) -> tuple[bool, str]:
    """The seed check of 2026-11-24 (README.md): a difference in one direction counts only
    if every run of one arm beats every run of the other in that direction, and the arm
    difference is larger in size than either end of the seed-only contrast's interval."""
    direction = 1 if mean > 0 else -1
    ordered = all(direction * total > 0 for total in pair_totals)
    reach = max(abs(seed_only[1]), abs(seed_only[2]))
    larger = abs(mean) > reach
    why = []
    if not ordered:
        why.append("the four run-against-run totals do not all point this way")
    if not larger:
        why.append(f"the difference is within the seed-only contrast's reach ({100 * reach:.2f} points)")
    return ordered and larger, "; ".join(why)


def reading(low: float, high: float, clear: bool, why: str) -> str:
    if (low > 0 or high < 0) and not clear:
        return f"not separable from seed noise ({why}): no change to filtering; the owner decides on more seeds"
    if low > 0:
        return "targeting helps beyond the same amount of data"
    if high < 0:
        return "passed-task data helps more: stop filtering on failures"
    return f"not shown: the fv3 gain is explained by more data at this resolution (a targeting effect above {100 * high:.2f} points is ruled out)"


def main() -> None:
    if not SESSION_VERSION.is_file() or not SESSION_VERSION.read_text(encoding="utf-8").strip():
        raise SystemExit(f"STOP: no {SESSION_VERSION.name}: the four session passes must record their one server version")
    print(f"session server version: {SESSION_VERSION.read_text(encoding='utf-8').strip()}")
    keys = [t["id"] for t in json.loads((FV3 / "tasks_frozen.json").read_text(encoding="utf-8"))["tasks"]]
    if len(keys) != TASKS or len(set(keys)) != TASKS:
        raise SystemExit(f"STOP: expected {TASKS} unique fv3 tasks, found {len(keys)}")
    runs = {tag: load(where, tag) for members in ARMS.values() for where, tag in members}
    for tag, results in runs.items():
        if set(results) != set(keys):
            raise SystemExit(f"STOP: {tag} does not cover the {TASKS} tasks ({len(results)} results)")
    keys = distill.scored_keys(keys)
    total = len(keys)
    failure = {t: {k: distill.filter_failure_class(r[k].get("run") or {}) for k in keys} for t, r in runs.items()}
    passed = {t: {k: failure[t][k] is None for k in keys} for t in runs}

    print(f"first attempt, {total} tasks: passed, failed, coded / return code / wrong output")
    for tag in runs:
        classes = [c for c in failure[tag].values() if c]
        print(f"  {tag:8s} {total - len(classes):5d} {len(classes):5d}  "
              f"{classes.count('coded')} / {classes.count('rc')} / {classes.count('wrong')}")

    arm = {name: {k: sum(passed[t][k] for _, t in members) / len(members) for k in keys} for name, members in ARMS.items()}

    def arms(a: str, b: str) -> tuple[str, float, float, float]:
        mean, low, high = interval([arm[a][k] - arm[b][k] for k in keys])
        return f"{100 * mean:+.2f} points [{100 * low:+.2f}, {100 * high:+.2f}]", low, high, mean

    def runs_diff(a: str, b: str) -> str:
        mean, low, high = interval([passed[a][k] - passed[b][k] for k in keys])
        gained = sum(1 for k in keys if passed[a][k] and not passed[b][k])
        lost = sum(1 for k in keys if passed[b][k] and not passed[a][k])
        return (f"{100 * mean:+.2f} points [{100 * low:+.2f}, {100 * high:+.2f}], gained {gained}, lost {lost}, "
                f"sign test p={sign_test(gained, lost):.3g}")

    (_, t1), (_, t2) = ARMS["targeted"]
    (_, c1), (_, c2) = ARMS["control"]
    # A contrast with one run of each arm on each side: it holds no targeting effect.
    seed_only = interval([(passed[t1][k] + passed[c2][k]) / 2 - (passed[t2][k] + passed[c1][k]) / 2 for k in keys])
    pair_totals = [sum(passed[t].values()) - sum(passed[c].values()) for t in (t1, t2) for c in (c1, c2)]
    text, low, high, mean = arms("targeted", "control")
    clear, why = seed_check(mean, pair_totals, seed_only)
    print(f"\nTHE READING: targeted minus control, two seeds each, {total} tasks\n  {text}")
    print(f"  seed check: seed-only contrast, {{{t1}, {c2}}} minus {{{t2}, {c1}}}: {100 * seed_only[0]:+.2f} points "
          f"[{100 * seed_only[1]:+.2f}, {100 * seed_only[2]:+.2f}]; targeted-run minus control-run totals "
          f"{', '.join(f'{total:+d}' for total in pair_totals)}")
    print(f"  -> {reading(low, high, clear, why)}")
    print("\nreported, not deciding")
    print(f"  control minus baseline: {arms('control', 'baseline')[0]}")
    print(f"  targeted minus baseline: {arms('targeted', 'baseline')[0]}")
    for (_, t), (_, c) in zip(ARMS["targeted"], ARMS["control"]):
        print(f"  {t} minus {c}: {runs_diff(t, c)}")
    for name, ((_, a), (_, b)) in ARMS.items():
        print(f"  seed gap, {name}: {runs_diff(a, b)}")
    for t, c in ((t1, c2), (t2, c1)):
        print(f"  {t} minus {c}: {runs_diff(t, c)}")
    print("  targeted runs re-answered in this session against their 2026-11-06 answers (fv3):")
    for tag, (where, first) in FIRST_ANSWERS.items():
        before = load(where, first)
        now = runs[tag]
        same_program = sum(1 for k in keys if (now[k].get("source_code") or "") == (before[k].get("source_code") or ""))
        before_pass = {k: distill.filter_failure_class(before[k].get("run") or {}) is None for k in keys}
        same_class = sum(1 for k in keys if passed[tag][k] == before_pass[k])
        print(f"    {tag}: same first program on {same_program} of {total}, same pass or fail on {same_class}; "
              f"passed {sum(passed[tag].values())} now, {sum(before_pass.values())} then")


if __name__ == "__main__":
    main()
