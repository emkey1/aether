#!/usr/bin/env python3
"""One analysis tool for paired readings (roadmap B1).

    python3 tools/aether_paired.py --arm NAME=RUN[,RUN...] --arm NAME=RUN[,RUN...] \
        [--tasks TASKS_FROZEN.json ...] [--pass filter|first|final] [--drop-infra] [--with-defects] \
        [--resamples 10000] [--seed 42] [--json]

Reads the first arm minus the second, with tasks as the unit. A RUN is one report (`.json` or `.json.gz`), a
directory holding one pass's suite reports (`tuned__*.json[.gz]`, as the score scripts write them; the smoke report
is left out), or a quoted glob of report files taken together as one run (a board's per-suite files, for example
`'results/<board>/<model>__*__r0.json.gz'`). An arm with two or more runs (seeds, or repeats) is averaged task by
task before the difference is taken, so the bootstrap resamples tasks with their runs kept together: the
task-clustered interval.

A RUN may end in `#VARIANT` (a variant's guide name, `doc_name`) and `@REPEAT` (a repeat index), in that order:
`report.json.gz#medium@1`. A report holding more than one variant or repeat is refused until the run names one,
so the two arms of an A/B kept in one report are `--arm a=FILE#card --arm b=FILE#medium`.

Passes:
  filter  first attempt by `aether_distill.filter_failure_class` (the fresh-pool readings: fv3, c1, la, fep);
  first   first attempt by the harness's `classify_attempt` (the benchmark's FA);
  final   first attempt, or resolved after repair (the benchmark's FX).

A case the harness could not measure (filter: `infra_failed` or no attempt, as `aether_distill`'s filter stage
reads it; first and final: `case_is_infra_failed`) says nothing about the model. Any such case among the paired
tasks is refused; `--drop-infra` leaves those tasks out of every run instead, and says how many.

A task that a batch's `known_defects.json` lists (its expected output contradicts its own wording, and every prompt
showed both) is left out of every run, and the first line says how many. `--with-defects` counts them, which gives a
reading as it was recorded before 2026-12-09.

`--tasks` gives the task set and its order (one or more `tasks_frozen.json`, concatenated in the order given); every
run must cover exactly that set. Without it, every run must cover the same set, taken in the first run's order.

Printed: each run's passed and failed counts; THE DIFFERENCE, the mean of the per-task arm difference with a
percentile bootstrap interval (10,000 resamples, `random.Random(42)`, drawn as the R1 and R2 scripts draw them, so
their committed readings reproduce exactly); every cross-arm run pair's difference, gained and lost tasks and a
two-sided sign test; each arm's seed gap; with two runs an arm, the seed check of 2026-11-24 in R1's
direction-aware form (`training/distill/c1-20261118/compare.py`); and a resolution row for the instrument.

The seed check matches runs by position: give both arms' seeds in the same order. Its seed-only contrast,
{a1, b2} minus {a2, b1}, holds no arm effect only then. It assumes independent seeds; for identical repeats it says
it does not apply. R2's script reads it for a gain only and adds a condition on the base seeds' gap
(`training/training_runs/qwen35-4b-la/compare.py`); those stay in that study's rule.

The resolution row gives the within-arm discordance q (the mean over each arm's run pairs) and the A/A null's 95%
half-width 1.96 sqrt((q / 2T)(1/R_a + 1/R_b)), which is B3's 1.96 sqrt(q / (T R)) when both arms have R runs
(`results/decisions/b3_ab_variance_step0.py`), beside the seed-only contrast's and this reading's half-widths.

The tool reports; it does not decide. A study's reading rule stays in its README, and Q15's classes and seed rule
arrive with B4. Held-out suites (`SEALED_MANIFESTS`, and a report that names no tasks file, by the histogram tools'
`held_out_suite`) are never paired: their reports give pass and fail totals per suite only (Q5), and nothing prints
a task id or program text.
"""

from __future__ import annotations

import argparse
import collections
import glob
import gzip
import json
import math
import pathlib
import random
import sys

TOOLS = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(TOOLS))
import aether_distill as distill  # noqa: E402
import aether_doc_bench as adb  # noqa: E402
from aether_failure_histogram import held_out_suite  # noqa: E402  (one definition of "held out", Q5)

RESAMPLES = 10_000
SEED = 42
Z95 = 1.96
PASSES = ("filter", "first", "final")


class Stop(SystemExit):
    """A refusal: the inputs cannot be paired as given."""


def read_json(path: pathlib.Path) -> dict:
    raw = path.read_bytes()
    return json.loads(gzip.decompress(raw) if path.suffix == ".gz" else raw)


def unmeasured(case: dict, kind: str) -> bool:
    if kind == "filter":
        return bool(case.get("infra_failed")) or not (case.get("attempts") or [])
    return adb.case_is_infra_failed(case)


def case_class(case: dict, kind: str) -> str | None:
    """None for a pass, else a failure class name (for counting only). Under `final`, the last attempt's class."""
    attempts = case.get("attempts") or []
    if kind == "filter":
        return distill.filter_failure_class(attempts[0].get("run") or {})
    if adb.classify_attempt(adb.first_attempt_of(case)) == "pass":
        return None
    if kind == "first":
        return adb.classify_attempt(adb.first_attempt_of(case))
    if case.get("resolved_after_repair"):
        return None
    return adb.classify_attempt(attempts[-1] if attempts else case)


class Run:
    """One run: per-task pass or fail on the paired tasks, the unmeasured ones, held-out totals, and counts."""

    def __init__(self, label: str, kind: str, spec: str = "", identity: str = ""):
        self.label = label
        self.spec = spec or label
        self.identity = identity or self.spec
        self.kind = kind
        self.passed: dict[str, bool] = {}
        self.unmeasured: set[str] = set()
        self.classes: dict[str, int] = {}
        self.class_of: dict[str, str] = {}  # a failed task's class
        self.held: dict[str, list[int]] = {}  # suite -> [cases, passed, unmeasured]

    def add_report(self, report: dict, name: str, variant: str | None, repeat: int | None) -> None:
        cases = select_cases(report, name, variant, repeat)
        suite = held_out_suite(report.get("tasks_file"))
        if suite:
            tally = self.held.setdefault(suite, [0, 0, 0])
            for case in cases:
                tally[0] += 1
                if unmeasured(case, self.kind):
                    tally[2] += 1
                elif case_class(case, self.kind) is None:
                    tally[1] += 1
            return
        for case in cases:
            key = str(case.get("task_id"))
            if key in self.passed or key in self.unmeasured:
                raise Stop(f"STOP: {self.label}: a task id appears in two of its reports ({name} is the second)")
            if unmeasured(case, self.kind):
                self.unmeasured.add(key)
                continue
            cls = case_class(case, self.kind)
            self.passed[key] = cls is None
            if cls is not None:
                self.classes[cls] = self.classes.get(cls, 0) + 1
                self.class_of[key] = cls

    def covers(self) -> set[str]:
        return set(self.passed) | self.unmeasured


def select_cases(report: dict, name: str, variant: str | None, repeat: int | None) -> list[dict]:
    variants = [(d, v) for d in report.get("destinations") or [] for v in d.get("variants") or []]
    if variant is not None:
        variants = [(d, v) for d, v in variants if v.get("doc_name") == variant]
        if not variants:
            raise Stop(f"STOP: {name} has no variant with doc_name {variant!r}")
    if len(variants) != 1:
        names = sorted({str(v.get("doc_name")) for _, v in variants})
        raise Stop(f"STOP: {name} holds {len(variants)} destination-variant blocks (doc_name {', '.join(names)}): "
                   f"name one as RUN#VARIANT")
    cases = list(variants[0][1].get("results") or [])
    repeats = sorted({int(c.get("repeat_index") or 0) for c in cases})
    if repeat is not None:
        cases = [c for c in cases if int(c.get("repeat_index") or 0) == repeat]
        if not cases:
            raise Stop(f"STOP: {name} has no repeat {repeat}")
    elif len(repeats) > 1:
        raise Stop(f"STOP: {name} holds repeats {repeats[0]} to {repeats[-1]}: name one as RUN@REPEAT, one run per "
                   f"repeat")
    return cases


def short_label(path: pathlib.Path) -> str:
    """A report's stem without the harness's prefixes (`report__filter_v3_c1s.json.gz` -> `v3_c1s`); a directory's
    last two path parts (`.../out/r0` -> `out/r0`)."""
    if path.is_dir():
        return "/".join(path.resolve().parts[-2:])
    name = path.name
    for suffix in (".gz", ".json"):
        name = name[: -len(suffix)] if name.endswith(suffix) else name
    for prefix in ("report__filter_", "filter_", "report__", "tuned__"):
        if name.startswith(prefix):
            return name[len(prefix):]
    return name


def run_files(spec: str) -> tuple[list[pathlib.Path], str, str]:
    """The report files of one run, its short label and an identity for duplicate checks."""
    path = pathlib.Path(spec)
    if any(ch in spec for ch in "*?["):
        files = sorted(pathlib.Path(p) for p in glob.glob(spec))
        files = [f for f in files if f.is_file()]
        if not files:
            raise Stop(f"STOP: {spec}: the pattern matches no report")
        return files, spec, "glob:" + ",".join(str(f.resolve()) for f in files)
    if path.is_dir():
        files = sorted(p for p in path.iterdir()
                       if p.name.startswith("tuned__") and p.name.split(".")[0] != "tuned__smoke"
                       and (p.name.endswith(".json") or p.name.endswith(".json.gz")))
        if not files:
            raise Stop(f"STOP: {spec}: no tuned__*.json[.gz] reports")
        stems = [f.name.split(".")[0] for f in files]
        if len(set(stems)) != len(stems):
            raise Stop(f"STOP: {spec}: a suite has both a .json and a .json.gz report")
        return files, short_label(path), str(path.resolve())
    if path.is_file():
        return [path], short_label(path), str(path.resolve())
    raise Stop(f"STOP: no such run: {spec}")


def split_selectors(spec: str) -> tuple[str, str | None, int | None]:
    """`PATH[#VARIANT][@REPEAT]` -> (PATH, VARIANT, REPEAT)."""
    repeat = None
    head, at, tail = spec.rpartition("@")
    if at and tail.isdigit():
        spec, repeat = head, int(tail)
    path, hash_, variant = spec.partition("#")
    return path, (variant or None) if hash_ else None, repeat


def load_run(spec: str, kind: str) -> Run:
    path, variant, repeat = split_selectors(spec)
    files, label, identity = run_files(path)
    suffix = (f"#{variant}" if variant else "") + (f"@{repeat}" if repeat is not None else "")
    run = Run(label + suffix, kind, spec, identity + suffix)
    for f in files:
        run.add_report(read_json(f), f.name, variant, repeat)
    return run


def task_keys(task_files: list[str]) -> list[str]:
    keys = []
    for f in task_files:
        data = read_json(pathlib.Path(f))
        keys.extend(str(t["id"]) for t in data["tasks"])
    if len(set(keys)) != len(keys):
        raise Stop(f"STOP: the task files repeat a task id ({len(keys)} ids, {len(set(keys))} unique)")
    return keys


# --- statistics, drawn exactly as the R1 and R2 scripts draw them


def interval(diffs: list[float], resamples: int = RESAMPLES, seed: int = SEED) -> tuple[float, float, float]:
    rng = random.Random(seed)
    n = len(diffs)
    means = sorted(sum(rng.choices(diffs, k=n)) / n for _ in range(resamples))
    return sum(diffs) / n, means[int(0.025 * resamples)], means[int(0.975 * resamples) - 1]


def sign_test(a: int, b: int) -> float:
    n, k = a + b, min(a, b)
    return min(1.0, 2 * sum(math.comb(n, i) for i in range(k + 1)) / 2 ** n) if n else 1.0


def seed_check(mean: float, pair_totals: list[int], seed_only: tuple[float, float, float]) -> tuple[bool, str]:
    """The seed check of 2026-11-24, in R1's direction-aware form: every run of one arm beats every run of the
    other in the direction of the difference, and the difference is larger in size than either end of the
    seed-only contrast's interval. It says nothing about the interval itself."""
    direction = 1 if mean > 0 else -1
    ordered = all(direction * total > 0 for total in pair_totals)
    reach = max(abs(seed_only[1]), abs(seed_only[2]))
    why = []
    if not ordered:
        why.append("the run-against-run totals do not all point this way")
    if not abs(mean) > reach:
        why.append(f"the difference is within the seed-only contrast's reach ({100 * reach:.2f} points)")
    return not why, "; ".join(why)


def aa_half_width(q: float, tasks: int, runs_a: int, runs_b: int) -> float:
    return Z95 * math.sqrt(q / (2 * tasks) * (1 / runs_a + 1 / runs_b))


# --- the comparison


def compare(arms: dict[str, list[Run]], keys: list[str] | None = None, resamples: int = RESAMPLES,
            seed: int = SEED, pairs: bool = True, drop_infra: bool = False,
            leave_out: set[str] | None = None) -> dict:
    """arms: two names in order (the first minus the second), each a list of runs.

    leave_out: task ids no run is scored on (`aether_distill.known_defect_ids()`); the runs must still cover them."""
    if len(arms) != 2:
        raise Stop("STOP: a paired reading takes exactly two arms")
    if resamples < 100:
        raise Stop("STOP: --resamples must be at least 100")
    (name_a, runs_a), (name_b, runs_b) = arms.items()
    every = runs_a + runs_b
    if not runs_a or not runs_b:
        raise Stop("STOP: an arm has no runs")
    if len({r.identity for r in every}) != len(every):
        raise Stop("STOP: the same run is given twice")
    if len({r.label for r in every}) != len(every):
        for r in every:  # short labels collide: use the specs as given
            r.label = r.spec
    kinds = {r.kind for r in every}
    if len(kinds) != 1:
        raise Stop(f"STOP: the runs were read with different passes: {sorted(kinds)}")
    if keys is None:
        first = every[0]
        keys = [k for k in list(first.passed) + sorted(first.unmeasured)]
    for r in every:
        if r.covers() != set(keys):
            raise Stop(f"STOP: {r.label} does not cover the {len(keys)} paired tasks ({len(r.covers())} results)")
    if len({tuple(sorted(r.held)) for r in every}) != 1:
        raise Stop("STOP: the runs do not hold the same held-out suites")
    lost_to_infra = set().union(*(r.unmeasured for r in every))
    if lost_to_infra and not drop_infra:
        counts = ", ".join(f"{r.label} {len(r.unmeasured)}" for r in every if r.unmeasured)
        raise Stop(f"STOP: unmeasured (infra-failed) cases among the paired tasks ({counts}): re-run them, or "
                   f"give --drop-infra to leave those {len(lost_to_infra)} tasks out of every run")
    keys = [k for k in keys if k not in lost_to_infra]
    defects = set(leave_out or ()) & set(keys)
    keys = [k for k in keys if k not in defects]
    n = len(keys)

    def classes(r: Run) -> dict[str, int]:
        left = collections.Counter(r.class_of[k] for k in defects if k in r.class_of)
        return {c: count - left[c] for c, count in sorted(r.classes.items()) if count - left[c]}

    result = {
        "arms": [name_a, name_b], "tasks": n, "dropped_unmeasured": len(lost_to_infra),
        "left_out_defects": len(defects), "pass": every[0].kind,
        "resamples": resamples, "seed": seed,
        "runs": [{"arm": arm, "label": r.label, "passed": sum(r.passed[k] for k in keys),
                  "failed": n - sum(r.passed[k] for k in keys), "unmeasured": len(r.unmeasured),
                  "classes": classes(r),
                  "held_out": {s: {"cases": t[0], "passed": t[1], "unmeasured": t[2]} for s, t in sorted(r.held.items())}}
                 for arm, runs in arms.items() for r in runs],
    }
    if n == 0:
        result["difference"] = None
        return result

    def arm_mean(runs: list[Run]) -> dict[str, float]:
        return {k: sum(r.passed[k] for r in runs) / len(runs) for k in keys}

    def run_pair(a: Run, b: Run) -> dict:
        gained = sum(1 for k in keys if a.passed[k] and not b.passed[k])
        lost = sum(1 for k in keys if b.passed[k] and not a.passed[k])
        out = {"a": a.label, "b": b.label, "gained": gained, "lost": lost, "p": sign_test(gained, lost),
               "total_diff": sum(a.passed[k] for k in keys) - sum(b.passed[k] for k in keys)}
        if pairs:
            out["mean"], out["low"], out["high"] = interval([a.passed[k] - b.passed[k] for k in keys], resamples, seed)
        return out

    mean_a, mean_b = arm_mean(runs_a), arm_mean(runs_b)
    mean, low, high = interval([mean_a[k] - mean_b[k] for k in keys], resamples, seed)
    result["difference"] = {"mean": mean, "low": low, "high": high, "excludes_zero": low > 0 or high < 0}
    result["pairs"] = [run_pair(a, b) for a in runs_a for b in runs_b]
    result["seed_gaps"] = {arm: [run_pair(runs[i], runs[j]) for i in range(len(runs)) for j in range(i + 1, len(runs))]
                           for arm, runs in arms.items()}
    qs = [(p["gained"] + p["lost"]) / n for gaps in result["seed_gaps"].values() for p in gaps]
    if len(runs_a) == 2 and len(runs_b) == 2:
        (a1, a2), (b1, b2) = runs_a, runs_b
        seed_only = interval([(a1.passed[k] + b2.passed[k]) / 2 - (a2.passed[k] + b1.passed[k]) / 2 for k in keys],
                             resamples, seed)
        totals = [p["total_diff"] for p in result["pairs"]]
        met, why = seed_check(mean, totals, seed_only)
        if not any(qs):
            met, why = None, "the runs within each arm are identical (repeats, not seeds): the check does not apply"
        result["seed_check"] = {"seed_only": {"mean": seed_only[0], "low": seed_only[1], "high": seed_only[2]},
                                "matched": [[a1.label, b1.label], [a2.label, b2.label]],
                                "contrast": f"{{{a1.label}, {b2.label}}} minus {{{a2.label}, {b1.label}}}",
                                "pair_totals": totals, "met": met, "why": why}
    else:
        result["seed_check"] = {"met": None, "why": f"not run: it takes two runs an arm ({len(runs_a)} and "
                                                    f"{len(runs_b)} here)"}
    q = sum(qs) / len(qs) if qs else None
    resolution = {"tasks": n, "runs_a": len(runs_a), "runs_b": len(runs_b), "within_arm_q": q,
                  "reading_half_width": (high - low) / 2}
    if q:  # q is unknown without two runs in an arm, and 0 for identical repeats: no noise estimate either way
        resolution["aa_half_width"] = aa_half_width(q, n, len(runs_a), len(runs_b))
        if "seed_only" in result["seed_check"]:
            s = result["seed_check"]["seed_only"]
            resolution["seed_only_half_width"] = (s["high"] - s["low"]) / 2
    result["resolution"] = resolution
    return result


# --- printing


def pts(x: float) -> str:
    return f"{100 * x:+.2f}"


def span(d: dict) -> str:
    return f"{pts(d['mean'])} points [{pts(d['low'])}, {pts(d['high'])}]"


def pair_line(p: dict) -> str:
    head = f"{span(p)}, " if "mean" in p else f"total {p['total_diff']:+d}, "
    return f"{p['a']} minus {p['b']}: {head}gained {p['gained']}, lost {p['lost']}, sign test p={p['p']:.3g}"


def render(res: dict) -> str:
    a, b = res["arms"]
    n = res["tasks"]
    head = f"pass: {res['pass']}; {n} paired tasks"
    if res["dropped_unmeasured"]:
        head += f" ({res['dropped_unmeasured']} unmeasured in some run, left out of every run by --drop-infra)"
    if res.get("left_out_defects"):
        head += (f" ({res['left_out_defects']} with a defective expected output left out, see {distill.KNOWN_DEFECTS}; "
                 "--with-defects counts them)")
    lines = [f"{head}; {res['resamples']} resamples, seed {res['seed']}", "",
             f"runs: passed, failed ({'final' if res['pass'] == 'final' else 'first'}-attempt failure classes)"]
    for r in res["runs"]:
        classes = ", ".join(f"{k} {v}" for k, v in r["classes"].items())
        extra = f"; unmeasured {r['unmeasured']}" if r["unmeasured"] else ""
        lines.append(f"  {r['arm']:>10s}  {r['label']}: {r['passed']} {r['failed']} ({classes}){extra}")
    held = res["runs"][0]["held_out"]
    if held:
        lines += ["", "held-out suites, not paired (Q5): passed of cases"]
        for suite in held:
            cells = []
            for r in res["runs"]:
                t = r["held_out"][suite]
                cells.append(f"{r['label']} {t['passed']}/{t['cases']}" + (f" ({t['unmeasured']} unmeasured)"
                                                                          if t["unmeasured"] else ""))
            lines.append(f"  {suite}: " + "; ".join(cells))
    if res["difference"] is None:
        lines += ["", "no paired tasks: held-out totals only"]
        return "\n".join(lines)
    runs_a = sum(1 for r in res["runs"] if r["arm"] == a)
    runs_b = len(res["runs"]) - runs_a
    d = res["difference"]
    lines += ["", f"THE DIFFERENCE (reported; a study's reading rule is in its README): {a} minus {b}, "
                  f"{runs_a} and {runs_b} run(s), {n} tasks, task-clustered",
              f"  {span(d)}; the interval {'excludes' if d['excludes_zero'] else 'includes'} zero"]
    s = res["seed_check"]
    if "seed_only" in s:
        lines.append(f"  seed check, runs matched by position ({'; '.join(' with '.join(m) for m in s['matched'])}): "
                     f"seed-only contrast {s['contrast']}: {span(s['seed_only'])}; "
                     f"run-against-run totals {', '.join(f'{t:+d}' for t in s['pair_totals'])}")
        verdict = {True: "met", False: "not met: " + s["why"], None: s["why"]}[s["met"]]
        lines.append(f"  seed check {verdict}" if s["met"] is not None else f"  seed check: {verdict}")
    else:
        lines.append(f"  seed check {s['why']}")
    lines += ["", "run pairs across arms"] + [f"  {pair_line(p)}" for p in res["pairs"]]
    for arm, gaps in res["seed_gaps"].items():
        for p in gaps:
            lines.append(f"  seed gap, {arm}: {pair_line(p)}")
    r = res["resolution"]
    q = "-" if r["within_arm_q"] is None else f"{100 * r['within_arm_q']:.1f}%"
    aa = f"{100 * r['aa_half_width']:.2f}" if "aa_half_width" in r else "-"
    so = f"{100 * r['seed_only_half_width']:.2f}" if "seed_only_half_width" in r else "-"
    lines += ["", "resolution (95% half-widths, points)",
              "| tasks T | runs R_a, R_b | within-arm discordance q | A/A null 1.96 sqrt((q/2T)(1/R_a + 1/R_b)) "
              "| seed-only contrast | this reading |",
              "|---|---|---|---|---|---|",
              f"| {r['tasks']} | {r['runs_a']}, {r['runs_b']} | {q} | {aa} | {so} | {100 * r['reading_half_width']:.2f} |"]
    if r["within_arm_q"] == 0:
        lines.append("(the runs within each arm are identical: no noise estimate)")
    return "\n".join(lines)


def parse_arm(text: str) -> tuple[str, list[str]]:
    name, sep, runs = text.partition("=")
    if not sep or not name or not runs:
        raise Stop(f"STOP: --arm wants NAME=RUN[,RUN...], got {text!r}")
    return name, [r for r in runs.split(",") if r]


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--arm", action="append", required=True, help="NAME=RUN[,RUN...]; give exactly two, first minus second")
    ap.add_argument("--tasks", action="append", default=[], help="tasks_frozen.json giving the task set and order")
    ap.add_argument("--pass", dest="kind", choices=PASSES, default="filter")
    ap.add_argument("--drop-infra", action="store_true", help="leave tasks unmeasured in any run out of every run")
    ap.add_argument("--with-defects", action="store_true",
                    help="count the tasks a batch's known_defects.json lists (a reading as recorded before 2026-12-09)")
    ap.add_argument("--resamples", type=int, default=RESAMPLES)
    ap.add_argument("--seed", type=int, default=SEED)
    ap.add_argument("--json", action="store_true", help="print the result as JSON")
    args = ap.parse_args(argv)
    if len(args.arm) != 2:
        raise Stop("STOP: give exactly two --arm")
    arms = {}
    for text in args.arm:
        name, specs = parse_arm(text)
        if name in arms:
            raise Stop(f"STOP: arm {name} given twice")
        arms[name] = [load_run(s, args.kind) for s in specs]
    keys = task_keys(args.tasks) if args.tasks else None
    res = compare(arms, keys, args.resamples, args.seed, drop_infra=args.drop_infra,
                  leave_out=set() if args.with_defects else distill.known_defect_ids())
    print(json.dumps(res, indent=1, sort_keys=True) if args.json else render(res))
    return 0


if __name__ == "__main__":
    sys.exit(main())
