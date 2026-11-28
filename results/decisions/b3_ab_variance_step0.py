#!/usr/bin/env python3
"""B3 step 0 (roadmap step 4): task-by-arm variance in the archived A/Bs under bench/results.

Reported, not deciding (class C). B3 asks whether a local A/A shows discordance low enough that fewer than
fifteen repeats resolve 3 points, and how long one repeat takes. No local A/A exists yet; this reads what the
archive holds: every interleaved A/B, the cross-board pairs that share tasks, seeds and compiler, the one
same-seed rerun, and every arm run at more than one repeat (repeat r runs at seed 42 + r, so two repeats of
one arm are a different-seed A/A).

    python3 results/decisions/b3_ab_variance_step0.py > results/decisions/b3_ab_variance_step0_2026-11-28.md

Light reads only: packed reports are opened and their first attempts classified with the harness's own
`first_attempt_of` and `classify_attempt` (tools/aether_doc_bench.py); nothing is compiled, run or fetched.
Deterministic: no resampling. Only counts and rates are printed, never a task id, program source, stderr or
prompt. Held-out suites (SEALED_MANIFESTS in tools/aether_specialization_corpus_policy.py, by tasks_file
basename; a report naming no tasks file counts as held out) contribute per-suite pass and fail totals only.
"""
from __future__ import annotations

import argparse
import collections
import gzip
import hashlib
import json
import math
import pathlib
import statistics
import sys

REPO = pathlib.Path(__file__).resolve().parents[2]
UNNAMED_SUITE = "(no tasks_file)"
UNMEASURED = ("infra_failed", "not_sent")
Z95 = 1.959964
Z80 = 0.841621  # one-sided 80% power
HOSTED, LOCAL = "hosted", "local"
R = "bench/results/"
MIN_T = 20  # a floor from fewer tasks is shown in section 7 but left out of the summary

# Two-arm comparisons. Each arm is (label, report directories, doc_name); cases pair on
# (destination, suite, task, repeat), and only tasks every arm answered enter the comparison.
STUDIES = (
    dict(key="g1_ab", src="g1_ab_20261013", design="interleaved A/B", serving=HOSTED,
         what="medium guide 2026-09-05-1 against the G1 draft",
         arms=(("current", (R + "g1_ab_20261013",), "medium_current"),
               ("G1 draft", (R + "g1_ab_20261013",), "medium_g1"))),
    dict(key="small_dense", src="small_ab_20261026", design="interleaved A/B", serving=HOSTED,
         what="small guide 2026-10-26-1 against the dense rewrite",
         arms=(("current", (R + "small_ab_20261026",), "small_current"),
               ("dense", (R + "small_ab_20261026",), "small_dense"))),
    dict(key="small_hostcut", src="small_ab_hostcut_20261026", design="interleaved A/B", serving=HOSTED,
         what="small guide 2026-10-26-1 against the host-section cut",
         arms=(("current", (R + "small_ab_hostcut_20261026",), "small_current"),
               ("cut", (R + "small_ab_hostcut_20261026",), "small_hostcut"))),
    dict(key="card_ab", src="card_ab_20261119", design="interleaved A/B", serving=LOCAL,
         what="card 2026-10-20-2 against 2026-11-19-1",
         arms=(("old card", (R + "card_ab_20261119",), "card_old"),
               ("new card", (R + "card_ab_20261119",), "card_new"))),
    dict(key="b1_hosted", src="b0_openrouter_20261010/B1", design="interleaved A/B", serving=HOSTED,
         what="traps, medium guide against the card",
         arms=(("medium", (R + "b0_openrouter_20261010/B1",), "medium"),
               ("card", (R + "b0_openrouter_20261010/B1",), "card"))),
    dict(key="b1_devstral4", src="b0_devstral_mlx4bit_20261011/B1", design="interleaved A/B", serving=LOCAL,
         what="traps, medium guide against the card",
         arms=(("medium", (R + "b0_devstral_mlx4bit_20261011/B1",), "medium"),
               ("card", (R + "b0_devstral_mlx4bit_20261011/B1",), "card"))),
    dict(key="b1_local", src="b0_20261007/B1", design="interleaved A/B", serving=LOCAL,
         what="traps, medium guide against the card",
         arms=(("medium", (R + "b0_20261007/B1", R + "b0_20261007/B1/infra_pending"), "medium"),
               ("card", (R + "b0_20261007/B1", R + "b0_20261007/B1/infra_pending"), "card"))),
    dict(key="b0_small", src="b0_openrouter_20261010 B0 / B0-small", design="cross-board A/B", serving=HOSTED,
         what="medium guide against the small guide, same frozen tasks and seeds",
         arms=(("medium", (R + "b0_openrouter_20261010/B0",), "medium"),
               ("small", (R + "b0_openrouter_20261010/B0-small",), "small"))),
    dict(key="b0_p0_hosted", src="b0_openrouter_20261010 B0 / P0", design="cross-board A/B", serving=HOSTED,
         what="medium guide against the card on v2_pos + cs",
         arms=(("medium", (R + "b0_openrouter_20261010/B0",), "medium"),
               ("card", (R + "b0_openrouter_20261010/P0",), "card"))),
    dict(key="b0_p0_devstral4", src="b0_devstral_mlx4bit_20261011 B0 / P0", design="cross-board A/B",
         serving=LOCAL, what="medium guide against the card on v2_pos + cs",
         arms=(("medium", (R + "b0_devstral_mlx4bit_20261011/B0",), "medium"),
               ("card", (R + "b0_devstral_mlx4bit_20261011/P0",), "card"))),
    dict(key="devstral_weights", src="b0_20261007 B0 / b0_devstral_mlx4bit_20261011 B0", design="weights contrast",
         serving=LOCAL, what="one model, Q8_0 against MLX 4-bit weights, medium guide, same seeds",
         dests=("mid-devstral-small-2",),
         arms=(("Q8_0", (R + "b0_20261007/B0",), "medium"),
               ("4-bit", (R + "b0_devstral_mlx4bit_20261011/B0",), "medium"))),
    dict(key="same_seed", src="small_ab_20261026 / small_ab_hostcut_20261026", design="same-seed rerun (A/A)",
         serving=HOSTED, what="small guide 2026-10-26-1 run twice, same seeds and provider",
         arms=(("board 1", (R + "small_ab_20261026",), "small_current"),
               ("board 2", (R + "small_ab_hostcut_20261026",), "small_current"))),
)
# Arms read only for their between-repeat floor (not already an arm above), and directories read only for
# their held-out totals.
WITHIN_ONLY = (
    ((R + "b0_openrouter_20261010/B0",), "medium", HOSTED),
    ((R + "b0_20261007/B0",), "medium", LOCAL),
    ((R + "b0_openrouter_20261010/S0",), "medium", HOSTED),
)
TOTALS_ONLY = (R + "local_tiers_20260811",)

# What was read and why, and what was not. Static: it records the selection, not a measurement.
SELECTION = (
    ("bench/results/g1_ab_20261013", "used", "interleaved A/B, 2 hosted models, 1 repeat: between-arm only"),
    ("bench/results/small_ab_20261026", "used", "interleaved A/B, 1 hosted model, 3 repeats"),
    ("bench/results/small_ab_hostcut_20261026", "used",
     "interleaved A/B, 3 repeats; its current arm repeats board 1's on the same seeds: the one same-seed A/A"),
    ("bench/results/card_ab_20261119", "used", "the only local guide A/B with one guide per arm; 1 repeat"),
    ("bench/results/b0_openrouter_20261010", "used, in part",
     "B1 (medium and card interleaved, 3 models x 3 repeats); B0 against B0-small and B0 against P0 as "
     "cross-board pairs (same frozen tasks, seeds 42 + r, compiler); every 3-repeat arm for its floor, S0 "
     "included. BP (Python lane) left to I1's step 0. Hosted Bonsai's B0 read for its floor only"),
    ("bench/results/b0_20261007", "used, in part",
     "local 3-repeat B0 arms (Bonsai, prism-coder-7b, devstral Q8_0 with one unit missing) for their floor; "
     "local B1 (2 models, 1 repeat) as an A/B; one-repeat B0 rows (two qwen models, one qwen3.5-9b unit), "
     "B0-full (cloud, 1 repeat, unseeded) and P0 (1 repeat, one arm) give no pair and were not used"),
    ("bench/results/b0_devstral_mlx4bit_20261011", "used",
     "the companion local set b0_20261007's README points to: B1 interleaved at 3 repeats, B0 against P0, "
     "and the Q8_0 against 4-bit weights contrast with b0_20261007"),
    ("bench/results/local_tiers_20260811", "totals only",
     "its one archived report is a held-out frontier suite (SEALED_MANIFESTS): per-suite totals, no "
     "discordance; the repeated spec pass its README mentions is not archived"),
    ("bench/results/replays_20261012", "not used",
     "replays recompile stored programs under a new compiler: no new samples, so no sampling noise to read"),
    ("on-device boards (`bench/results/afm3_20261008` and its follow-up of 2026-10-11)", "not read",
     "outside this brief; an on-device model, not a candidate panel model"),
    ("local repeat figures under training/ (roadmap item 2)", "not read",
     "fine-tune scoring repeats belong to R3's and I8's step 0"),
)


def import_helpers(repo: pathlib.Path):
    sys.path.insert(0, str(repo / "tools"))
    import aether_doc_bench as bench  # noqa: E402
    from aether_specialization_corpus_policy import SEALED_MANIFESTS  # noqa: E402
    return bench, SEALED_MANIFESTS


def held_out_suite(tasks_file, sealed) -> str | None:
    if not tasks_file:
        return UNNAMED_SUITE
    name = pathlib.PurePosixPath(str(tasks_file).replace("\\", "/")).name
    return name if name in sealed else None


def suite_name(tasks_file) -> str:
    return pathlib.PurePosixPath(str(tasks_file).replace("\\", "/")).name.removesuffix(".json")


class Archive:
    """Every unit report in the directories asked for, read once."""

    def __init__(self, repo: pathlib.Path, bench, sealed):
        self.repo, self.bench, self.sealed = repo, bench, sealed
        self.cases: dict[tuple[str, str], list[dict]] = {}   # (dir, doc) -> cases
        self.units: dict[str, list[dict]] = {}               # dir -> unit timing rows
        self.held: collections.Counter = collections.Counter()
        self.read: set[str] = set()

    def load_dir(self, rel: str) -> None:
        if rel in self.read:
            return
        self.read.add(rel)
        self.units[rel] = []
        root = self.repo / rel
        paths = sorted(p for p in root.iterdir() if p.is_file() and "__" in p.name
                       and (p.name.endswith(".json.gz") or p.name.endswith(".json")))
        for path in paths:
            raw = path.read_bytes()
            report = json.loads(gzip.decompress(raw) if path.name.endswith(".gz") else raw)
            if "destinations" not in report:
                continue
            held = held_out_suite(report.get("tasks_file"), self.sealed)
            if held:
                for dest in report["destinations"]:
                    for variant in dest.get("variants", []):
                        for case in variant.get("results", []):
                            cls = self.bench.classify_attempt(self.bench.first_attempt_of(case))
                            key = (rel, held)
                            self.held[key + ("first attempts",)] += 1
                            if cls in UNMEASURED:
                                self.held[key + ("unmeasured",)] += 1
                            elif cls == "pass":
                                self.held[key + ("pass",)] += 1
                            else:
                                self.held[key + ("fail",)] += 1
                continue
            suite = suite_name(report["tasks_file"])
            ncases, reps = 0, set()
            for dest in report["destinations"]:
                dest_id = dest.get("destination_id", "")
                for variant in dest.get("variants", []):
                    doc = variant.get("doc_name", "")
                    bucket = self.cases.setdefault((rel, doc), [])
                    for case in variant.get("results", []):
                        first = self.bench.first_attempt_of(case)
                        cls = self.bench.classify_attempt(first)
                        src = (first.get("source_code") or "").strip()
                        rep = int(case.get("repeat_index") or 0)
                        reps.add(rep)
                        ncases += 1
                        bucket.append(dict(dest=dest_id, suite=suite, task=case.get("task_id"), rep=rep,
                                           seed=case.get("seed"), cls=cls,
                                           prog=hashlib.sha256(src.encode()).hexdigest() if src else None))
                if dest_id:
                    self.units[rel].append(dict(dest=dest_id, rep=min(reps) if len(reps) == 1 else None,
                                                cases=ncases, created=report.get("created_at_unix"),
                                                updated=report.get("updated_at_unix"),
                                                resumed=len(report.get("resumed") or []),
                                                patched=int(report.get("patched_no_generation_cases") or 0)))

    def arm_cases(self, dirs, doc) -> list[dict]:
        out = []
        for rel in dirs:
            self.load_dir(rel)
            out += self.cases.get((rel, doc), [])
        return out


# ---------------------------------------------------------------- statistics

def measured(c: dict) -> bool:
    return c["cls"] not in UNMEASURED


def passed(c: dict) -> int:
    return int(c["cls"] == "pass")


def mean(xs):
    xs = list(xs)
    return sum(xs) / len(xs) if xs else float("nan")


def var1(xs):
    xs = list(xs)
    if len(xs) < 2:
        return float("nan")
    m = mean(xs)
    return sum((x - m) ** 2 for x in xs) / (len(xs) - 1)


def by_task(cases):
    """(suite, task) -> {repeat: case}, measured cases only."""
    out: dict = collections.defaultdict(dict)
    for c in cases:
        if measured(c):
            out[(c["suite"], c["task"])][c["rep"]] = c
    return out


def within_arm(cases) -> dict:
    """Between-repeat discordance of one arm on one destination: every pair of repeats of a task."""
    tasks = by_task(cases)
    pairs = flips = flips_noprog = both_prog = identical = mixed = ntasks = same_seed = 0
    for reps in tasks.values():
        rs = sorted(reps)
        if len(rs) < 2:
            continue
        ntasks += 1
        outcomes = {passed(reps[r]) for r in rs}
        mixed += len(outcomes) > 1
        for i, a in enumerate(rs):
            for b in rs[i + 1:]:
                ca, cb = reps[a], reps[b]
                pairs += 1
                same_seed += ca["seed"] is not None and ca["seed"] == cb["seed"]
                if passed(ca) != passed(cb):
                    flips += 1
                    flips_noprog += ca["prog"] is None or cb["prog"] is None
                if ca["prog"] and cb["prog"]:
                    both_prog += 1
                    identical += ca["prog"] == cb["prog"]
    return dict(tasks=ntasks, pairs=pairs, flips=flips, flips_noprog=flips_noprog, both_prog=both_prog,
                identical=identical, mixed=mixed, same_seed=same_seed,
                q=flips / pairs if pairs else float("nan"))


def anova(cells: dict, tasks, arms, reps) -> dict:
    """Method-of-moments components for a balanced tasks x arms x repeats table of 0/1 outcomes
    (tasks random, arms fixed). With one repeat, task-by-arm and repeat noise are not separable."""
    T, A, Rn = len(tasks), len(arms), len(reps)
    allv = [cells[(t, a, r)] for t in tasks for a in arms for r in reps]
    gm = mean(allv)
    yt = {t: mean(cells[(t, a, r)] for a in arms for r in reps) for t in tasks}
    ya = {a: mean(cells[(t, a, r)] for t in tasks for r in reps) for a in arms}
    yta = {(t, a): mean(cells[(t, a, r)] for r in reps) for t in tasks for a in arms}
    ms_t = A * Rn * sum((yt[t] - gm) ** 2 for t in tasks) / (T - 1)
    out = dict(T=T, A=A, R=Rn)
    ms_e = (sum((cells[(t, a, r)] - yta[(t, a)]) ** 2 for t in tasks for a in arms for r in reps)
            / (T * A * (Rn - 1))) if Rn > 1 else None
    if A > 1:
        ms_ta = Rn * sum((yta[(t, a)] - yt[t] - ya[a] + gm) ** 2 for t in tasks for a in arms) / ((T - 1) * (A - 1))
        out["task"] = max(0.0, (ms_t - ms_ta) / (A * Rn))
        if ms_e is not None:
            out["task_x_arm"] = max(0.0, (ms_ta - ms_e) / Rn)
            out["repeat"] = ms_e
        else:
            out["task_x_arm+repeat"] = ms_ta
    else:
        out["task"] = max(0.0, (ms_t - ms_e) / Rn)
        out["repeat"] = ms_e
    return out


def balanced(arm_cases: list[list[dict]]):
    """Tasks measured under every arm at every repeat any of them ran."""
    maps = [by_task(cs) for cs in arm_cases]
    reps = sorted({r for m in maps for v in m.values() for r in v})
    tasks = sorted(k for k in set.intersection(*(set(m) for m in maps))
                   if all(all(r in m[k] for r in reps) for m in maps))
    cells = {(t, i, r): passed(maps[i][t][r]) for t in tasks for i in range(len(maps)) for r in reps}
    return tasks, reps, cells


def paired_components(tasks, reps, cells) -> dict:
    """The paired difference B - A per task: its mean, the spread of the task-level effect (sigma2_delta)
    and the within-task, per-repeat noise (sigma2_w). With one repeat only their sum is known."""
    d = {t: [cells[(t, 1, r)] - cells[(t, 0, r)] for r in reps] for t in tasks}
    dbar = [mean(v) for v in d.values()]
    T, Rn = len(tasks), len(reps)
    out = dict(T=T, R=Rn, D=mean(dbar))
    V = var1(dbar)
    if Rn > 1:
        sw = mean(var1(v) for v in d.values())
        out["sw"] = sw
        out["sdelta"] = max(0.0, V - sw / Rn)
        # Normal-theory standard error of V - sw / R (V on T - 1 df, sw on T (R - 1) df, independent).
        out["sdelta_se"] = math.sqrt(2 * V * V / (T - 1) + 2 * (sw / Rn) ** 2 / (T * (Rn - 1)))
    else:
        out["svd"] = V
    return out


def half_width(T: int, Rn: int, sw: float, sdelta: float = 0.0, z: float = Z95) -> float:
    return z * math.sqrt((sdelta + sw / Rn) / T)


def power_at_zero(h: float, T: int, Rn: int, sw: float, sdelta: float = 0.0) -> float:
    """Probability that the 95% lower bound clears -h when the true difference is 0."""
    se = math.sqrt((sdelta + sw / Rn) / T)
    x = h / se - Z95
    return 0.5 * (1 + math.erf(x / math.sqrt(2)))


def repeats_needed(h: float, T: int, sw: float, sdelta: float = 0.0, z: float = Z95):
    """Smallest R with z * sqrt((sdelta + sw / R) / T) <= h, or None when sdelta alone exceeds it."""
    room = h * h * T / (z * z) - sdelta
    if room <= 0:
        return None
    return max(1, math.ceil(sw / room - 1e-12))


# ---------------------------------------------------------------- formatting

def pct(k, n, digits=1) -> str:
    return f"{100 * k / n:.{digits}f}%" if n else "-"


def f3(x) -> str:
    return "-" if x is None or (isinstance(x, float) and math.isnan(x)) else f"{x:.3f}"


def fr(x) -> str:
    return "not reachable" if x is None else str(x)


def table(head, rows, align=None) -> list[str]:
    align = align or ["---"] * len(head)
    out = ["| " + " | ".join(head) + " |", "|" + "|".join(align) + "|"]
    out += ["| " + " | ".join(str(c) for c in row) + " |" for row in rows]
    return out


def num_align(n_text: int, n: int) -> list[str]:
    return ["---"] * n_text + ["---:"] * (n - n_text)


# ---------------------------------------------------------------- main

def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--repo", default=str(REPO), help="repository root (default: this script's repo)")
    ap.add_argument("--half-width", type=float, default=3.0, help="target 95%% half-width in points (default 3)")
    ap.add_argument("--ref-tasks", type=int, nargs="+", default=[73, 126],
                    help="board sizes to state repeats for (default: 73, the guide board; 126, the fine-tune benchmark)")
    ap.add_argument("--date", default="2026-11-28", help="date printed in the title")
    args = ap.parse_args()
    repo = pathlib.Path(args.repo).resolve()
    bench, sealed = import_helpers(repo)
    arc = Archive(repo, bench, sealed)
    h = args.half_width / 100.0
    refs = args.ref_tasks
    out: list[str] = []
    w = out.append

    # ---- load the comparisons
    studies = []
    for s in STUDIES:
        arm_all = [arc.arm_cases(dirs, doc) for _, dirs, doc in s["arms"]]
        dests = sorted(set.intersection(*({c["dest"] for c in cs} for cs in arm_all)))
        if s.get("dests"):
            dests = [d for d in dests if d in s["dests"]]
        per_dest = []
        for dest in dests:
            arms = [[c for c in cs if c["dest"] == dest] for cs in arm_all]
            common = set.intersection(*({(c["suite"], c["task"]) for c in cs} for cs in arms))
            arms = [[c for c in cs if (c["suite"], c["task"]) in common] for cs in arms]
            per_dest.append((dest, arms))
        studies.append((s, per_dest))
    within_sources = []
    seen = set()
    for s in STUDIES:
        for _, dirs, doc in s["arms"]:
            if (dirs, doc) not in seen:
                seen.add((dirs, doc))
                within_sources.append((dirs, doc, s["serving"]))
    for dirs, doc, serving in WITHIN_ONLY:
        if (dirs, doc) not in seen:
            seen.add((dirs, doc))
            within_sources.append((dirs, doc, serving))
    for rel in TOTALS_ONLY:
        arc.load_dir(rel)

    # ---- header
    w(f"# B3 step 0: task-by-arm variance in the archived A/Bs ({args.date})")
    w("")
    w("**Item:** roadmap B3, *The local panel and its noise floor*: does a local A/A show discordance low enough "
      "that fewer than fifteen repeats resolve 3 points, and how long is one repeat? Step 0 (roadmap step 4) "
      "tabulates task-by-arm variance in the archived A/Bs.")
    w("")
    w("**Reported, not deciding (roadmap step 4, class C).** Nothing here changes a repeat count, a margin or a "
      "reading rule; Q15's fifteen repeats stand until B3 itself reports.")
    w("")
    w("Produced by (from the repo root):")
    w("")
    w("```sh")
    w(f"python3 results/decisions/b3_ab_variance_step0.py > results/decisions/b3_ab_variance_step0_{args.date}.md")
    w("```")
    w("")
    w("The script opens the packed reports, classifies each case's first attempt with the harness's own "
      "`first_attempt_of` and `classify_attempt` (`tools/aether_doc_bench.py`) and counts. It compiles, runs and "
      "fetches nothing and resamples nothing, so it is deterministic. Only counts and rates are printed: no task "
      "id, program source, stderr or prompt. Held-out suites (`SEALED_MANIFESTS` in "
      "`tools/aether_specialization_corpus_policy.py`, by `tasks_file` basename; a report naming no tasks file "
      "counts as held out) contribute per-suite pass and fail totals only.")
    w("")
    w("## Inputs")
    w("")
    rows = []
    for rel in sorted(arc.read):
        n = sum(1 for p in (repo / rel).iterdir() if p.is_file() and "__" in p.name
                and (p.name.endswith(".json.gz") or p.name.endswith(".json")))
        rows.append((f"`{rel}/`", n))
    out += table(["directory (unit reports read, not recursive)", "reports"], rows, ["---", "---:"])
    w("")
    w("What was used and what was not:")
    w("")
    out += table(["source", "use", "why"], [(f"`{a}`" if a.startswith("bench/") else a, b, c) for a, b, c in SELECTION])
    w("")
    w("Definitions. A *case* is one task answered once by one destination under one arm at one repeat; only its "
      "first attempt is read. *Unmeasured*: the first attempt is `infra_failed` or `not_sent`; such a case leaves "
      "every pair it is in. *No program*: a measured first attempt whose source is empty (the model used its "
      "budget without returning a program); it counts as a failure. *Pass among programs* is the pass share of "
      "first attempts that held a program: descriptive only, as B3 says. Repeat r runs at seed 42 + r, so two "
      "repeats of one arm differ in seed (the sampling-noise A/A); the same-seed rerun is the only pair with equal "
      "seeds (the server-nondeterminism A/A). Destination ids are the archived aliases; `or-` ones are hosted.")
    w("")

    # ---- table 1: arms
    w("## 1. Arms: first-attempt pass and no-program shares")
    w("")
    w("Over the tasks every arm of the comparison answered (a cross-board pair keeps only the shared suites).")
    w("")
    rows = []
    for s, per_dest in studies:
        for dest, arms in per_dest:
            for (label, _, _), cs in zip(s["arms"], arms):
                m = [c for c in cs if measured(c)]
                prog = [c for c in m if c["prog"]]
                tasks = {(c["suite"], c["task"]) for c in cs}
                reps = {c["rep"] for c in cs}
                rows.append((s["key"], s["serving"], dest, label, len(tasks), len(reps), len(m), len(cs) - len(m),
                             f"{sum(map(passed, m))} ({pct(sum(map(passed, m)), len(m))})",
                             f"{len(m) - len(prog)} ({pct(len(m) - len(prog), len(m))})",
                             f"{sum(map(passed, prog))}/{len(prog)} ({pct(sum(map(passed, prog)), len(prog))})"))
    out += table(["comparison", "serving", "destination", "arm", "tasks", "repeats", "measured", "unmeasured",
                  "first-attempt pass", "no program", "pass among programs (descriptive)"], rows,
                 num_align(4, 11))
    w("")
    w("Comparisons: " + "; ".join(f"`{s['key']}` = {s['design']} in `{s['src']}`, {s['what']}" for s, _ in studies) + ".")
    w("")

    # ---- table 2: within-arm floors
    w("## 2. Between-repeat discordance within an arm (different-seed A/A floor)")
    w("")
    w("Every pair of repeats of one arm on one task and destination, both measured. *Flip*: one passes and the "
      "other does not. *q* = flips / pairs, the share of task pairs whose outcome flips: what an A/A of two "
      "identical arms at different seeds would show on matched cases. *Mixed tasks*: tasks whose repeats do not "
      "all agree. The variance columns split this arm's 0/1 first-attempt outcomes into a task part (some tasks "
      "are hard) and a repeat part (the same task flips between runs); the repeat part is q / 2.")
    w("")
    rows, floors = [], []
    for dirs, doc, serving in within_sources:
        cases = arc.arm_cases(dirs, doc)
        for dest in sorted({c["dest"] for c in cases}):
            cs = [c for c in cases if c["dest"] == dest]
            wa = within_arm(cs)
            if not wa["pairs"]:
                continue
            tasks, reps, cells = balanced([cs])
            comp = anova(cells, tasks, [0], reps) if len(tasks) > 1 and len(reps) > 1 else {}
            tot = (comp.get("task") or 0) + (comp.get("repeat") or 0)
            m = [c for c in cs if measured(c)]
            src = " + ".join(d.removeprefix(R) for d in dirs)
            rows.append((src, doc, serving, dest, wa["tasks"], len({c["rep"] for c in cs}), wa["pairs"],
                         wa["flips"], pct(wa["flips"], wa["pairs"]), pct(sum(map(passed, m)), len(m)),
                         f"{wa['mixed']} ({pct(wa['mixed'], wa['tasks'])})",
                         pct(wa["flips_noprog"], wa["flips"], 0) if wa["flips"] else "-",
                         f"{wa['identical']}/{wa['both_prog']}",
                         f3(comp.get("task")), f3(comp.get("repeat")),
                         pct(comp.get("repeat") or 0, tot, 0) if tot else "-"))
            if wa["same_seed"]:
                rows[-1] = rows[-1][:3] + (rows[-1][3] + " (seed repeats!)",) + rows[-1][4:]
            floors.append(dict(label=f"{src} {doc}", serving=serving, dest=dest, T=wa["tasks"], q=wa["q"],
                               R=len({c["rep"] for c in cs}), kind="different-seed A/A (within arm)",
                               pass_share=sum(map(passed, m)) / len(m), noprog=wa["flips_noprog"],
                               flips=wa["flips"], identical=(wa["identical"], wa["both_prog"])))
    out += table(["source", "arm", "serving", "destination", "tasks", "repeats", "pairs", "flips", "q",
                  "arm pass", "mixed tasks", "flips with a no-program side", "identical first programs",
                  "sigma2 task", "sigma2 repeat", "repeat share"], rows, num_align(4, 16))
    w("")
    hosted_q = [f["q"] for f in floors if f["serving"] == HOSTED]
    local_q = [f["q"] for f in floors if f["serving"] == LOCAL]
    w(f"Median q over arms: hosted {pct(statistics.median(hosted_q), 1)} ({len(hosted_q)} arm rows), "
      f"local {pct(statistics.median(local_q), 1)} ({len(local_q)} arm rows). q is about the average of "
      "2p(1 - p) over tasks, so it depends on how many tasks sit near a 50% pass rate: compare arms of similar "
      "pass rate, and the same model across serving where the archive has one (Bonsai, local ternary against "
      "hosted int4; different weights, so not a clean serving contrast).")
    w("")

    # ---- table 3 and 4: between-arm, same-seed
    w("## 3. Between-arm discordance on matched (task, destination, repeat)")
    w("")
    w("Both arms measured on the same task, destination and repeat (same seed). *A only* / *B only*: passes "
      "under that arm alone. For comparisons with more than one repeat, the within-arm q of each arm on the same "
      "tasks is beside it: a between-arm share near the within-arm q is what no difference between the arms "
      "looks like. The `same_seed` row is the server-nondeterminism A/A: one guide, the same seeds, two runs.")
    w("")
    rows, comps, between = [], [], {}
    for s, per_dest in studies:
        for dest, arms in per_dest:
            ka = {(c["suite"], c["task"], c["rep"]): c for c in arms[0] if measured(c)}
            kb = {(c["suite"], c["task"], c["rep"]): c for c in arms[1] if measured(c)}
            keys = sorted(set(ka) & set(kb))
            a_only = sum(1 for k in keys if passed(ka[k]) and not passed(kb[k]))
            b_only = sum(1 for k in keys if passed(kb[k]) and not passed(ka[k]))
            disc = a_only + b_only
            noprog = sum(1 for k in keys if passed(ka[k]) != passed(kb[k]) and (ka[k]["prog"] is None or kb[k]["prog"] is None))
            both = [k for k in keys if ka[k]["prog"] and kb[k]["prog"]]
            ident = sum(1 for k in both if ka[k]["prog"] == kb[k]["prog"])
            fa, fb = sum(passed(ka[k]) for k in keys), sum(passed(kb[k]) for k in keys)
            nrep = len({k[2] for k in keys})
            wq = [within_arm(cs) for cs in arms] if nrep > 1 else None
            rows.append((s["key"], s["serving"], dest, len({k[:2] for k in keys}), nrep, len(keys),
                         f"{fa} / {fb}", f"{100 * (fb - fa) / len(keys):+.1f}" if keys else "-",
                         a_only, b_only, pct(disc, len(keys)),
                         " / ".join(pct(x["flips"], x["pairs"]) for x in wq) if wq else "-",
                         pct(noprog, disc, 0) if disc else "-", f"{ident}/{len(both)}"))
            tasks, reps, cells = balanced(arms)
            comp = anova(cells, tasks, [0, 1], reps) if len(tasks) > 1 else {}
            pc = paired_components(tasks, reps, cells) if len(tasks) > 1 else {}
            comps.append((s, dest, comp, pc))
            between[(s["key"], dest)] = dict(q=disc / len(keys) if keys else float("nan"), pairs=len(keys),
                                             wq=[x["q"] for x in wq] if wq else None, ident=(ident, len(both)),
                                             noprog=noprog, disc=disc)
            if s["key"] == "same_seed":
                floors.append(dict(label="small_ab current, board 1 against board 2", serving=HOSTED, dest=dest,
                                   T=len({k[:2] for k in keys}), q=disc / len(keys) if keys else float("nan"),
                                   R=nrep, kind="same-seed A/A (rerun)"))
    out += table(["comparison", "serving", "destination", "tasks", "repeats", "matched pairs", "pass A / B",
                  "B - A (points)", "A only", "B only", "discordant", "within-arm q (A / B)",
                  "discordant with a no-program side", "identical first programs"], rows, num_align(3, 14))
    w("")

    # ---- table 5: components
    w("## 4. Variance components (task, task-by-arm, repeat)")
    w("")
    w("A linear (0/1) components-of-variance split by expected mean squares on the balanced part of each "
      "comparison: tasks measured under both arms at every repeat. *Task*: how much pass rates differ between "
      "tasks, whatever the arm. *Task-by-arm*: how much the arm's effect differs from task to task (a guide that "
      "helps some tasks and hurts others). *Repeat*: the same task, arm and destination flipping between runs. "
      "With one repeat the last two are not separable. Negative estimates are set to 0. The paired columns are "
      "the same split read on the per-task difference B - A: sigma2_delta is the spread of the true per-task "
      "effect (about twice task-by-arm), sigma2_w the per-repeat noise of a difference (about twice repeat).")
    w("")
    rows = []
    for s, dest, comp, pc in comps:
        if not comp:
            continue
        parts = [comp.get("task"), comp.get("task_x_arm"), comp.get("repeat"), comp.get("task_x_arm+repeat")]
        tot = sum(p for p in parts if p is not None)
        share = lambda x: pct(x, tot, 0) if (x is not None and tot) else "-"  # noqa: E731
        rows.append((s["key"], dest, comp["T"], comp["R"],
                     f"{f3(comp.get('task'))} ({share(comp.get('task'))})",
                     f"{f3(comp.get('task_x_arm'))} ({share(comp.get('task_x_arm'))})" if "task_x_arm" in comp else "-",
                     f"{f3(comp.get('repeat'))} ({share(comp.get('repeat'))})" if "repeat" in comp else "-",
                     f"{f3(comp.get('task_x_arm+repeat'))} ({share(comp.get('task_x_arm+repeat'))})"
                     if "task_x_arm+repeat" in comp else "-",
                     f"{100 * pc['D']:+.1f}", f3(pc.get("sdelta")), f3(pc.get("sdelta_se")), f3(pc.get("sw")),
                     f3(pc.get("svd"))))
    out += table(["comparison", "destination", "balanced tasks", "repeats", "task", "task-by-arm", "repeat",
                  "task-by-arm + repeat (1 repeat)", "B - A (points)", "sigma2_delta", "its approx. SE",
                  "sigma2_w", "var of d (1 repeat)"], rows, num_align(2, 13))
    w("")
    w("The standard error of sigma2_delta is the normal-theory one (V on T - 1 degrees of freedom, sigma2_w on "
      "T (R - 1)); 0/1 outcomes are not normal, so read it as a rough guide. The `same_seed` row, which has no "
      "true task-by-arm effect, shows what a null reads.")
    w("")

    # ---- table 6: wall clock
    w("## 5. Wall-clock per repeat, as the reports record it")
    w("")
    w("The reports carry `created_at_unix` and `updated_at_unix` per unit (one suite, one repeat, every arm of "
      "the unit interleaved) and no per-request time. *Span* = updated - created. A unit that was resumed or had "
      "cases re-run into it later (`resumed`, `patched_no_generation_cases`) has a span that includes the gap, so "
      "only *clean* units give seconds per case. Concurrency (workers per unit, lanes running side by side) is not "
      "recorded in the reports, so seconds per case are throughput as run, not latency. *Envelope*: first "
      "created to last updated over the units of one repeat; its median over repeats is shown.")
    w("")
    rows, timing = [], {}
    for rel in sorted(arc.units):
        units = arc.units[rel]
        for dest in sorted({u["dest"] for u in units}):
            us = [u for u in units if u["dest"] == dest and u["created"] and u["updated"]]
            if not us:
                continue
            clean = [u for u in us if not u["resumed"] and not u["patched"]]
            spc = [(u["updated"] - u["created"]) / u["cases"] for u in clean if u["cases"]]
            env = []
            for rep in sorted({u["rep"] for u in us if u["rep"] is not None}):
                ru = [u for u in us if u["rep"] == rep]
                env.append((max(u["updated"] for u in ru) - min(u["created"] for u in ru)) / 3600)
            med = statistics.median(spc) if spc else None
            timing[(rel, dest)] = dict(spc=med, env=statistics.median(env) if env else None)
            rows.append((rel.removeprefix(R), dest, len(us), len(clean),
                         sum(u["cases"] for u in us),
                         f"{med:.0f}" if med is not None else "-",
                         f"{73 * med / 3600:.1f}" if med is not None else "-",
                         f"{statistics.median(env):.1f}" if env else "-", len(env)))
    out += table(["directory", "destination", "units", "clean units", "cases (all arms)",
                  "median s per case (clean)", "h per 73-task arm-repeat at that rate",
                  "median envelope per repeat (h, all arms)", "repeats"], rows, num_align(2, 9))
    w("")

    # ---- table 7: held out
    w("## 6. Held-out suites: totals only")
    w("")
    if arc.held:
        rows = []
        for rel, suite in sorted({k[:2] for k in arc.held}):
            g = lambda name: arc.held.get((rel, suite, name), 0)  # noqa: E731
            rows.append((f"`{rel}/`", suite, g("first attempts"), g("pass"), g("fail"), g("unmeasured")))
        out += table(["directory", "suite", "first attempts", "pass", "fail", "unmeasured"], rows,
                     num_align(2, 6))
        w("")
        w("No discordance, variance or timing is computed for these.")
    else:
        w("None of the reports read is held out.")
    w("")

    # ---- table 8: resolution
    w("## 7. Resolution: repeats for a 95% half-width of "
      f"{args.half_width:g} points on a paired difference")
    w("")
    w("Reported, not deciding. The estimate is the mean over T tasks and R repeats of d = pass(B) - pass(A) on "
      "matched cases, with tasks as the unit (as the task-clustered bootstrap of D37d reads it).")
    w("")
    w("- **A/A null** (two arms that do not differ; the only noise is repeat noise). Each matched d is 0 or "
      "+-1, nonzero with probability q, so Var(mean d) = q / (T R) and the half-width is "
      "1.96 sqrt(q / (T R)). Repeats needed: **R = 1.96^2 q / (h^2 T)**; task-repeats needed: N = T R = "
      "1.96^2 q / h^2. q is the within-arm (or same-seed) discordance of tables 2 and 3.")
    w("- **A/B with a task-by-arm effect.** Var(mean d) = (sigma2_delta + sigma2_w / R) / T, so "
      "**R = sigma2_w / (h^2 T / 1.96^2 - sigma2_delta)**, and no number of repeats reaches h when "
      "sigma2_delta >= h^2 T / 1.96^2: past that point only more tasks narrow the interval.")
    w("- *Assumptions*: repeats are independent given the task (seed 42 + r on a hosted provider whose seeded "
      "sampling does not reproduce, or a local server; a server that returns the same program for different "
      "seeds breaks it, and the identical-program columns show where); a normal approximation to a sum of "
      "many small terms; the task pool is fixed and its per-task noise carries over to a pool of the same "
      "kind when T changes; arms' first attempts are scored the same way. A half-width of h gives only a 50% "
      "chance that the lower bound clears -h when the true difference is 0; the 80%-power column replaces "
      f"1.96 by 1.96 + 0.84, which multiplies R by {((Z95 + Z80) / Z95) ** 2:.2f}.")
    w("")
    rows = []
    for f in floors:
        N = math.ceil(Z95 ** 2 * f["q"] / (h * h))
        rows.append((f["kind"], f["label"], f["serving"], f["dest"], f["T"], pct(f["q"], 1), "-", "-", N,
                     f"{100 * half_width(f['T'], f['R'], f['q']):.1f} (R = {f['R']})", "0",
                     repeats_needed(h, f["T"], f["q"]),
                     *[repeats_needed(h, t, f["q"]) for t in refs],
                     repeats_needed(h, refs[0], f["q"], 0.0, Z95 + Z80)))
    for s, dest, comp, pc in comps:
        if not pc or s["key"] == "same_seed":
            continue
        T = pc["T"]
        if "sw" in pc:
            rows.append((f"A/B, {s['design']}", s["key"], s["serving"], dest, T, "-", f3(pc["sdelta"]),
                         f3(pc["sw"]), "-",
                         f"{100 * half_width(T, pc['R'], pc['sw'], pc['sdelta']):.1f} (R = {pc['R']})",
                         f"{100 * Z95 * math.sqrt(pc['sdelta'] / T):.1f}",
                         fr(repeats_needed(h, T, pc["sw"], pc["sdelta"])),
                         *[fr(repeats_needed(h, t, pc["sw"], pc["sdelta"])) for t in refs],
                         fr(repeats_needed(h, refs[0], pc["sw"], pc["sdelta"], Z95 + Z80))))
        else:
            v = pc["svd"]
            rows.append(("A/B, 1 repeat (lower bound)", s["key"], s["serving"],
                         dest, T, "-", "-", f"{f3(v)} (both)", math.ceil(Z95 ** 2 * v / (h * h)),
                         f"{100 * half_width(T, 1, v):.1f} (R = 1)", "unknown",
                         repeats_needed(h, T, v), *[repeats_needed(h, t, v) for t in refs],
                         repeats_needed(h, refs[0], v, 0.0, Z95 + Z80)))
    out += table(["kind", "source", "serving", "destination", "T", "q", "sigma2_delta", "sigma2_w",
                  "N task-repeats", "half-width as run (points)", "half-width floor at any R (points)",
                  "R at its own T", *[f"R at T = {t}" for t in refs],
                  f"R at T = {refs[0]}, 80% power at 0"], rows, num_align(4, 13 + len(refs)))
    w("")
    w("*Half-width as run*: the formula at the source's own T and repeats; for the two small-guide A/Bs it can "
      "be set beside the task-clustered bootstrap intervals in their READMEs. *Floor*: 1.96 sqrt(sigma2_delta / T), "
      "what infinitely many repeats would leave. For a one-repeat A/B (*lower bound*) the row treats all of "
      "Var(d) as repeat noise, which repeats would shrink; any task-by-arm part does not shrink, so the true R "
      "is at least the one shown, or not reachable. An A/B row with a large real effect (the dense rewrite, "
      "the card against the medium guide) has a large sigma2_delta because the effect itself varies by task; "
      "it says little about the noise of a near-null comparison, which is what a non-inferiority reading "
      "faces.")
    w("")

    # ---- table 9: the small resolution table
    w(f"## 8. Resolution summary: repeats for +-{args.half_width:g} points at T = {refs[0]}")
    w("")
    w(f"The rows of section 7 grouped; floors from sources with fewer than {MIN_T} tasks are left out. A/B rows "
      f"are the comparisons whose mean difference B - A is within {2 * args.half_width:g} points (twice the "
      "half-width): the near-null case a non-inferiority reading meets. Medians, with ranges in brackets.")
    w("")

    def med_rng(xs, fmt):
        xs = sorted(xs)
        m = statistics.median(xs)
        return fmt(m) if xs[0] == xs[-1] else f"{fmt(m)} [{fmt(xs[0])}, {fmt(xs[-1])}]"

    groups = (
        ("hosted qwen3.5-9b, different seeds", lambda f: f["dest"] == "or-qwen35-9b" and f["kind"].startswith("different")),
        ("hosted qwen3.6-27b and -35b-a3b, different seeds",
         lambda f: f["dest"] in ("or-qwen36-27b", "or-qwen36-35b-a3b") and f["kind"].startswith("different")),
        ("hosted Bonsai (int4), different seeds", lambda f: f["dest"] == "or-bonsai2-27b-ternary"),
        ("local (Bonsai ternary, devstral-small-2, prism-coder-7b), different seeds",
         lambda f: f["serving"] == LOCAL and f["kind"].startswith("different")),
        ("hosted qwen3.5-9b, same seeds (rerun)", lambda f: f["kind"].startswith("same-seed")),
    )
    rows = []
    t0 = refs[0]
    for name, pick in groups:
        sel = [f for f in floors if pick(f) and f["T"] >= MIN_T]
        if not sel:
            continue
        rows.append((name, len(sel), med_rng([f["q"] for f in sel], lambda x: f"{100 * x:.1f}%"), "-",
                     med_rng([repeats_needed(h, t0, f["q"]) for f in sel], lambda x: f"{x:g}"),
                     med_rng([repeats_needed(h, t0, f["q"], 0.0, Z95 + Z80) for f in sel], lambda x: f"{x:g}"),
                     *[med_rng([repeats_needed(h, t, f["q"]) for f in sel], lambda x: f"{x:g}") for t in refs[1:]]))
    for s, dest, comp, pc in comps:
        if not pc or s["key"] == "same_seed" or abs(pc["D"]) > 2 * h:
            continue
        if "sw" in pc:
            rq = [repeats_needed(h, t, pc["sw"], pc["sdelta"]) for t in refs]
            rows.append((f"A/B `{s['key']}`, {dest} ({s['serving']}), sigma2_delta {pc['sdelta']:.3f}", 1,
                         "-", f"{100 * Z95 * math.sqrt(pc['sdelta'] / t0):.1f}",
                         fr(rq[0]), fr(repeats_needed(h, t0, pc["sw"], pc["sdelta"], Z95 + Z80)),
                         *[fr(x) for x in rq[1:]]))
        else:
            v = pc["svd"]
            rows.append((f"A/B `{s['key']}`, {dest} ({s['serving']}), 1 repeat: lower bound", 1, "-", "unknown",
                         f">= {repeats_needed(h, t0, v)}", f">= {repeats_needed(h, t0, v, 0.0, Z95 + Z80)}",
                         *[f">= {repeats_needed(h, t, v)}" for t in refs[1:]]))
    out += table(["source group", "rows", "q", f"half-width floor at T = {t0} (points)",
                  f"R at T = {t0}", f"R at T = {t0}, 80% power at 0", *[f"R at T = {t}" for t in refs[1:]]],
                 rows, num_align(1, 6 + len(refs) - 1))
    w("")

    # ---- what it shows
    def floor(label, dest):
        return next(f for f in floors if f["label"] == label and f["dest"] == dest)

    def comp_of(key, dest):
        return next(pc for s, d, _, pc in comps if s["key"] == key and d == dest)

    def rng(xs, fmt):
        xs = sorted(xs)
        return fmt(xs[0]) if xs[0] == xs[-1] else f"{fmt(xs[0])} to {fmt(xs[-1])}"

    P = lambda x: f"{100 * x:.1f}%"  # noqa: E731
    w("## What step 0 can and cannot show")
    w("")
    w("What the tables show (figures from the tables above, except where a README is cited):")
    w("")
    try:
        ss = between[("same_seed", "or-qwen35-9b")]
        fa, fb = floor("small_ab_20261026 small_current", "or-qwen35-9b"), \
            floor("small_ab_hostcut_20261026 small_current", "or-qwen35-9b")
        w(f"- **Hosted, same seeds against different seeds.** Running the small guide twice on the same seeds "
          f"flipped {P(ss['q'])} of matched first attempts; between repeats (different seeds) the same arm "
          f"flipped {P(fa['q'])} and {P(fb['q'])}. Same seeds made identical first programs more common "
          f"({ss['ident'][0]} of {ss['ident'][1]}, against {fa['identical'][0]} of {fa['identical'][1]} and "
          f"{fb['identical'][0]} of {fb['identical'][1]}) but did not lower the flip rate: on this provider the "
          "two A/A kinds read alike.")
    except StopIteration:
        pass
    local = [f for f in floors if f["serving"] == LOCAL and f["kind"].startswith("different")]
    hosted9 = [f for f in floors if f["dest"] == "or-qwen35-9b" and f["kind"].startswith("different")]
    hosted_big = [f for f in floors if f["dest"] in ("or-qwen36-27b", "or-qwen36-35b-a3b")
                  and f["kind"].startswith("different") and f["T"] >= 24]
    t0 = refs[0]
    if local:
        w(f"- **Local different-seed floors** ({len(local)} arm rows, {len({f['dest'] for f in local})} models, "
          f"arm pass {rng([f['pass_share'] for f in local], P)}): q {rng([f['q'] for f in local], P)}; "
          f"{sum(f['noprog'] for f in local)} of their {sum(f['flips'] for f in local)} flips involve an empty "
          f"attempt. At T = {t0} that is R = {rng([repeats_needed(h, t0, f['q']) for f in local], str)} for a "
          f"{args.half_width:g}-point half-width under the A/A null, "
          f"{rng([repeats_needed(h, t0, f['q'], 0.0, Z95 + Z80) for f in local], str)} for 80% power at a true 0.")
    if hosted9:
        w(f"- **Hosted qwen3.5-9b floors** ({len(hosted9)} arm rows): q {rng([f['q'] for f in hosted9], P)}, "
          f"with a pass and an empty attempt on the two sides of "
          f"{rng([f['noprog'] / f['flips'] for f in hosted9 if f['flips']], lambda x: f'{100 * x:.0f}%')} "
          f"of flips; R = {rng([repeats_needed(h, t0, f['q']) for f in hosted9 if f['T'] >= MIN_T], str)} at "
          f"T = {t0} ({rng([repeats_needed(h, t0, f['q'], 0.0, Z95 + Z80) for f in hosted9 if f['T'] >= MIN_T], str)} "
          f"for 80% power). The stronger hosted qwen models: q {rng([f['q'] for f in hosted_big], P)}.")
    try:
        fa = floor("small_ab_hostcut_20261026 small_current", "or-qwen35-9b")
        w(f"- **Where fifteen sits.** The hostcut README's \"about 15 repeats\" came from this board's "
          f"discordance (`bench/results/small_ab_hostcut_20261026/README.md:83-92`). From its current arm's "
          f"different-seed q ({P(fa['q'])}) the A/A formula gives R = {repeats_needed(h, t0, fa['q'])} for a "
          f"{args.half_width:g}-point half-width and {repeats_needed(h, t0, fa['q'], 0.0, Z95 + Z80)} for 80% "
          f"power at a true difference of 0. At fifteen repeats an A/A on that floor would clear -"
          f"{args.half_width:g} with probability about {100 * power_at_zero(h, t0, 15, fa['q']):.0f}%: fifteen "
          "buys the half-width, not the power.")
    except StopIteration:
        pass
    try:
        bl, bh = floor("b0_20261007/B0 medium", "mid-bonsai2-27b-ternary"), \
            floor("b0_openrouter_20261010/B0 medium", "or-bonsai2-27b-ternary")
        w(f"- **One model on both sides, medium guide, same tasks and seeds:** Bonsai local (ternary) q "
          f"{P(bl['q'])} at {P(bl['pass_share'])} pass; hosted (int4) q {P(bh['q'])} at "
          f"{P(bh['pass_share'])} pass, {100 * bh['noprog'] / bh['flips']:.0f}% of its flips against an empty "
          "attempt. Different weights, so this is not a clean serving contrast, but the hosted excess is "
          "mostly empty attempts.")
    except StopIteration:
        pass
    near = []
    for key, dest in (("same_seed", "or-qwen35-9b"), ("small_hostcut", "or-qwen35-9b"),
                      ("b0_small", "or-qwen35-9b")):
        try:
            pc = comp_of(key, dest)
        except StopIteration:
            continue
        near.append(f"`{key}` {pc['sdelta']:.3f} +- {pc['sdelta_se']:.3f} (B - A {100 * pc['D']:+.1f}, floor "
                    f"{100 * Z95 * math.sqrt(pc['sdelta'] / pc['T']):.1f} points at T = {pc['T']})")
    if near:
        w("- **Task-by-arm spread in comparisons with a small mean difference** (sigma2_delta +- approx. SE): "
          + "; ".join(near) + ". The same-seed A/A reads about zero and the host cut is within noise of zero, "
          "but the medium guide against the small guide, level on average, moves tasks both ways well beyond "
          "repeat noise (a cross-board pair whose boards ran about two days apart; the same-seed pair, hours "
          "apart, shows no such spread, so elapsed time alone is not the likely source). For a pair like that, "
          "repeats alone cannot bring a task-clustered interval on "
          f"{t0} tasks to +-{args.half_width:g} points; only more tasks can.")
    try:
        pc = comp_of("small_hostcut", "or-qwen35-9b")
        w(f"- **Check against a recorded interval:** for `small_hostcut` as run the formula gives +-"
          f"{100 * half_width(pc['T'], pc['R'], pc['sw'], pc['sdelta']):.1f} points; its README's task-clustered "
          "bootstrap reads -2.3 [-9.1, +4.6] (`bench/results/small_ab_hostcut_20261026/README.md:41`).")
    except StopIteration:
        pass
    tl = timing.get((R + "b0_devstral_mlx4bit_20261011/B0", "mid-devstral-small-2"), {})
    tb = timing.get((R + "b0_20261007/B0", "mid-bonsai2-27b-ternary"), {})
    tc = timing.get((R + "card_ab_20261119", "local-qwen35-9b-mlx8"), {})
    th = timing.get((R + "small_ab_hostcut_20261026", "or-qwen35-9b"), {})
    parts = []
    if tl.get("env") is not None:
        parts.append(f"local devstral-small-2 (4-bit), medium guide: {tl['env']:.1f} h envelope per repeat, "
                     f"{tl['spc']:.0f} s per case")
    if tb.get("env") is not None:
        parts.append(f"local Bonsai: {tb['env']:.1f} h, {tb['spc']:.0f} s per case")
    if tc.get("spc") is not None:
        parts.append(f"local qwen3.5-9b under the card: {tc['spc']:.0f} s per case on its clean units, "
                     f"{73 * tc['spc'] / 3600:.1f} h per 73-task arm-repeat at that rate")
    if th.get("spc") is not None:
        parts.append(f"hosted qwen3.5-9b, small guide: {th['spc']:.0f} s per case")
    if parts:
        tail = ""
        if tc.get("spc") is not None:
            tail = (" For the local 9B, fifteen repeats of two arms at that rate is on the order of "
                    f"{30 * 73 * tc['spc'] / 3600:.0f} h of generation, run serially.")
        w("- **How long one repeat took** (as recorded, concurrency unknown): " + "; ".join(parts) + "." + tail)
    w("")
    w("What it cannot show:")
    w("")
    w("- **No local same-seed A/A exists in the archive.** The one same-seed pair is hosted (one provider, one "
      "model, two boards hours apart on two compilers of the same day that no first attempt is known to "
      "separate), so it measures that "
      "provider's nondeterminism, not a local server's. B3's two A/A kinds still have to be run.")
    w("- **The local different-seed floors are few and old.** They come from the B0 baseline week (compiler "
      "2026-10-06-1, medium guide 2026-09-05-1, card 2026-10-07-1, frozen task copies that predate the "
      "snake_case surface) on three models (Bonsai ternary, devstral-small-2 in two weight formats, "
      "prism-coder-7b, which mostly answers with prose the compiler rejects). The local qwen3.5-9b, the 16K "
      "cohort's model, has only the one-repeat card A/B: no local within-arm floor for it.")
    w("- **Guides, compilers, harness and task manifests differ between comparisons**, so their q values are "
      "not one population: g1_ab and the small-guide boards ran current manifests, B0/B1/P0 the frozen copies; "
      "P0 ran a later harness than B0 (first attempts are scored the same way, the repair rule differs). "
      "Cross-board pairs were run days apart, not interleaved.")
    w("- **Hosted against local.** Hosted seeds do not reproduce case by case, so a hosted within-arm q and a "
      "hosted same-seed q measure much the same thing; a local server that honours seeds could make the "
      "same-seed q far smaller than the different-seed one. Only the different-seed kind is the null for a "
      "guide A/B (the roadmap's B3 wording); the identical-program columns show how deterministic each source "
      "was.")
    w("- **q depends on the model and the tasks.** A strong model near 95% pass has few tasks near 50% and a "
      "small q; a panel of weaker local models will sit higher. The resolution rows are per source, not a "
      "panel figure, and assume the planned board resembles the source's tasks.")
    w("- **No-program cases.** Where a model often returns no program (hosted qwen3.5-9b under every guide, most "
      "of all under the card), flips between a pass and an empty attempt carry much of q; the per-row share "
      "says how much. A larger "
      "output budget or a different server could move that share, so those floors are not portable.")
    w("- **Timing** is unit spans as recorded: no per-request time, concurrency not recorded, resumed and "
      "patched units excluded from the rate. It says roughly how long a repeat took on the day, not how long one "
      "will take on the planned panel.")
    w("- **Panels.** No archived A/B ran the 4 to 5 local destinations D37d's margin was set for; per-destination "
      "rows here would combine into a panel figure only under a reading rule B4 has not written.")
    print("\n".join(out))
    return 0


if __name__ == "__main__":
    sys.exit(main())
