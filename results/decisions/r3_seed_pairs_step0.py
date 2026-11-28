#!/usr/bin/env python3
"""R3 step 0 (docs/aether_roadmap.md, step 4): the committed pairs of fine-tune runs that differ only in
training seed, and how far apart each pair's two runs land.

Reported, not deciding (class C). Run from the repo root; it prints Markdown on stdout:

    python3 results/decisions/r3_seed_pairs_step0.py > results/decisions/r3_seed_pairs_step0_2026-11-28.md

Reads only committed packed reports (the aether_doc_bench format) and run configs (run.resolved.json). It runs
nothing. It prints counts and rates only: no task id, prompt, program text or stderr. Program text is only hashed
and compared for equality. Held-out suites (SEALED_MANIFESTS in tools/aether_specialization_corpus_policy.py)
contribute pass and fail totals per suite only: no discordance, interval or program comparison is computed for
them. A report whose suite cannot be told is treated as held out. Deterministic: every paired bootstrap draws
from a fresh random.Random(--seed), as the studies' own compare.py scripts do, so their printed seed gaps
reproduce here.
"""

from __future__ import annotations

import argparse
import datetime
import gzip
import hashlib
import json
import math
import pathlib
import random
import sys
from dataclasses import dataclass, field

TR = "training/training_runs"
DI = "training/distill"
FV3_ORDER = [f"{DI}/fv3-20261105/tasks_frozen.json"]
F123_ORDER = [f"{DI}/{b}/tasks_frozen.json" for b in ("f1-20261103", "f2-20261103", "f3-20261103")]
LA_ORDER = F123_ORDER + FV3_ORDER
MAIN = ("v2_pos", "hard_v2", "hard_nontoon", "cs")
HELD = ("frontier", "frontier_algo", "frontier_spec", "sealed_toon")

# Run-config pairs: each must differ in train.seed and in nothing else that shapes the weights.
CONFIG_PAIRS = {
    "12B v2": ("gemma4-12b-v2", "gemma4-12b-v2-s42"),
    "12B v3": ("gemma4-12b-v3", "gemma4-12b-v3-s42"),
    "12B c1": ("gemma4-12b-c1-r2", "gemma4-12b-c1-s42"),
    "12B late": ("gemma4-12b-v3-late", "gemma4-12b-v3-late-s42"),
    "12B branch": ("gemma4-12b-v3-branch-s3407", "gemma4-12b-v3-branch-s42"),
    "4B base": ("qwen35-4b-la-base-s3407", "qwen35-4b-la-base-s42"),
    "4B la": ("qwen35-4b-la-la-s3407", "qwen35-4b-la-la-s42"),
    "27B r7 3407/42": ("qwen38-27b-r7", "qwen38-27b-r7-s2"),
    "27B r7 3407/2026": ("qwen38-27b-r7", "qwen38-27b-r7-s3"),
    "27B r7 42/2026": ("qwen38-27b-r7-s2", "qwen38-27b-r7-s3"),
    "12B c1 retrain": ("gemma4-12b-c1", "gemma4-12b-c1-r2"),
}
# Keys that name or place a run, or record when it was resolved; none of them shapes the weights.
NAMING_KEYS = ("_note", "tag", "tmux", "resolved_at", "umbrella_commit", "score.memory_wait_hours")
NAMING_PREFIXES = ("paths.", "containers.")


@dataclass
class PoolReading:
    key: str
    size: str
    recipe: str
    config: str
    session: str
    order: list[str]
    a: tuple[str, list[str]]
    b: tuple[str, list[str]]
    primary: bool
    note: str = ""


@dataclass
class BenchReading:
    key: str
    size: str
    recipe: str
    config: str
    session: str
    a: tuple[str, str]
    b: tuple[str, str]
    primary: bool


def fv3(tag: str) -> str:
    return f"{DI}/fv3-20261105/report__filter_{tag}.json.gz"


def c1(tag: str) -> str:
    return f"{DI}/c1-20261118/report__filter_{tag}.json.gz"


def late(prefix: str, tag: str) -> str:
    return f"{TR}/gemma4-12b-late/report__{prefix}_{tag}.json.gz"


def la(tag: str) -> str:
    return f"{TR}/qwen35-4b-la/report__filter_qwen35-4b-la-{tag}.json.gz"


POOL_READINGS = [
    PoolReading("12b-v2-fv3", "12B", "v2 baseline", "12B v2",
                "fv3 session: scoring Mac, int8, Ollama 0.40.13", FV3_ORDER,
                ("3407", [fv3("v2")]), ("42", [fv3("v2_s42")]), True),
    PoolReading("12b-v3-fv3", "12B", "v3 targeted", "12B v3",
                "fv3 session: scoring Mac, int8, Ollama 0.40.13; seed 42's pass ran beside the others", FV3_ORDER,
                ("3407", [fv3("v3")]), ("42", [fv3("v3_s42")]), True),
    PoolReading("12b-v3-c1s", "12B", "v3 targeted (same weights, again)", "12B v3",
                "c1 session: scoring Mac, int8, Ollama 0.40.17", FV3_ORDER,
                ("3407", [c1("v3_c1s")]), ("42", [c1("v3_s42_c1s")]), False),
    PoolReading("12b-v3-latemac", "12B", "v3 targeted (same weights, again)", "12B v3",
                "late session: scoring Mac, int8, Ollama 0.40.17", FV3_ORDER,
                ("3407", [late("filter", "v3")]), ("42", [late("filter", "v3_s42")]), False),
    PoolReading("12b-v3-latehost", "12B", "v3 targeted (same weights, again)", "12B v3",
                "late preliminary session: the training host, bf16 vLLM, 16 requests at a time", FV3_ORDER,
                ("3407", [late("host", "v3")]), ("42", [late("host", "v3_s42")]), False),
    PoolReading("12b-c1-c1s", "12B", "c1 control (seed 3407 is the retrain c1-r2)", "12B c1",
                "c1 session: scoring Mac, int8, Ollama 0.40.17", FV3_ORDER,
                ("3407", [c1("c1")]), ("42", [c1("c1_s42")]), True),
    PoolReading("12b-late-mac", "12B", "v3 late layers only", "12B late",
                "late session: scoring Mac, int8, Ollama 0.40.17", FV3_ORDER,
                ("3407", [late("filter", "v3_late")]), ("42", [late("filter", "v3_late_s42")]), True),
    PoolReading("12b-late-host", "12B", "v3 late layers only (same weights, again)", "12B late",
                "late preliminary session: the training host, bf16 vLLM, 16 requests at a time", FV3_ORDER,
                ("3407", [late("host", "v3_late")]), ("42", [late("host", "v3_late_s42")]), False),
    PoolReading("12b-v2-1776", "12B", "v2 baseline (same weights as on the 1,026)", "12B v2",
                "scoring Mac, int8: seed 3407 in the f1, f2 and f3 passes, seed 42 in one fs42 pass two days later "
                "under unrelated load; server version not recorded", F123_ORDER,
                ("3407", [f"{DI}/{b}/report__filter.json.gz" for b in ("f1-20261103", "f2-20261103", "f3-20261103")]),
                ("42", [f"{DI}/fs42-20261105/report__filter.json.gz"]), True),
    PoolReading("4b-base", "4B", "base targets", "4B base",
                "la session: scoring Mac, bf16, Ollama 0.40.17", LA_ORDER,
                ("3407", [la("base-s3407")]), ("42", [la("base-s42")]), True),
    PoolReading("4b-la", "4B", "base plus the linear-attention names", "4B la",
                "la session: scoring Mac, bf16, Ollama 0.40.17", LA_ORDER,
                ("3407", [la("la-s3407")]), ("42", [la("la-s42")]), True),
]

BENCH_READINGS = [
    BenchReading("12b-v2-bf16", "12B", "v2 baseline", "12B v2",
                 "driver scoring on the training host, 16-bit vLLM, each run after its training",
                 ("3407", f"{TR}/gemma4-12b-v2/score"), ("42", f"{TR}/gemma4-12b-v2-s42/score"), True),
    BenchReading("12b-v3-bf16", "12B", "v3 targeted", "12B v3",
                 "driver scoring on the training host, 16-bit vLLM, each run after its training",
                 ("3407", f"{TR}/gemma4-12b-v3/score"), ("42", f"{TR}/gemma4-12b-v3-s42/score"), True),
    BenchReading("12b-v2-q8", "12B", "v2 baseline (same weights, int8)", "12B v2",
                 "scoring Mac, int8 Ollama, two days apart",
                 ("3407", f"{TR}/gemma4-12b-v2-q8/score"), ("42", f"{TR}/gemma4-12b-v2-s42-q8/score"), False),
    BenchReading("4b-base", "4B", "base targets", "4B base",
                 "driver scoring on the training host, 16-bit vLLM, each run after its training",
                 ("3407", f"{TR}/qwen35-4b-la-base-s3407/score"), ("42", f"{TR}/qwen35-4b-la-base-s42/score"), True),
    BenchReading("4b-la", "4B", "base plus the linear-attention names", "4B la",
                 "driver scoring on the training host, 16-bit vLLM, each run after its training",
                 ("3407", f"{TR}/qwen35-4b-la-la-s3407/score"), ("42", f"{TR}/qwen35-4b-la-la-s42/score"), True),
    BenchReading("27b-a", "27B", "r7", "27B r7 3407/42",
                 "main suites on the training host (vLLM), held-out on the scoring Mac (Ollama); grader 2026-10-19-3",
                 ("3407", f"{TR}/qwen38-27b-r7/score"), ("42", f"{TR}/qwen38-27b-r7-s2/score"), True),
    BenchReading("27b-b", "27B", "r7", "27B r7 3407/2026",
                 "main suites on the training host (vLLM), held-out on the scoring Mac (Ollama); grader 2026-10-19-3",
                 ("3407", f"{TR}/qwen38-27b-r7/score"), ("2026", f"{TR}/qwen38-27b-r7-s3/score"), True),
    BenchReading("27b-c", "27B", "r7", "27B r7 42/2026",
                 "main suites on the training host (vLLM), held-out on the scoring Mac (Ollama); grader 2026-10-19-3",
                 ("42", f"{TR}/qwen38-27b-r7-s2/score"), ("2026", f"{TR}/qwen38-27b-r7-s3/score"), True),
]

# Two passes of one set of weights on the 1,026 tasks: (weights, label a, path a, label b, path b, inferred).
REPEATS = [
    ("v3, seed 3407", "fv3", fv3("v3"), "c1 session", c1("v3_c1s"), False),
    ("v3, seed 3407", "c1 session", c1("v3_c1s"), "late Mac", late("filter", "v3"), False),
    ("v3, seed 3407", "late Mac", late("filter", "v3"), "late host", late("host", "v3"), False),
    ("v3, seed 42", "fv3", fv3("v3_s42"), "c1 session", c1("v3_s42_c1s"), False),
    ("v3, seed 42", "c1 session", c1("v3_s42_c1s"), "late Mac", late("filter", "v3_s42"), False),
    ("v3, seed 42", "late Mac", late("filter", "v3_s42"), "late host", late("host", "v3_s42"), False),
    ("v3, seed 42 (inferred)", "fv3", fv3("v3_s42"), "fbranch \"s42\"",
     f"{DI}/fbranch-20261108/report__filter_s42.json.gz", True),
    ("late, seed 3407", "late Mac", late("filter", "v3_late"), "late host", late("host", "v3_late"), False),
    ("late, seed 42", "late Mac", late("filter", "v3_late_s42"), "late host", late("host", "v3_late_s42"), False),
]

FBRANCH = {"s3407": f"{DI}/fbranch-20261108/report__filter_s3407.json.gz",
           "s42": f"{DI}/fbranch-20261108/report__filter_s42.json.gz"}

REJECTED = [
    ("`gemma4-12b-c1` against `gemma4-12b-c1-r2`",
     "Not a seed pair: the same config and seed 3407, retrained under a new tag after `gemma4-12b-c1` diverged at "
     "step 54 (`training/distill/c1-20261118/README.md`). The diverged run was never scored. `c1-r2` is used as the "
     "control arm's seed-3407 run, against `c1-s42`."),
    ("`gemma4-12b-v3-branch-s3407` against `-branch-s42` (fbranch-20261108)",
     "The configs differ only in seed, but no committed report holds the seed-42 branch's answers: see \"fbranch\" "
     "below. The seed-42 report most likely answered with `gemma4-12b-v3-s42`, so it appears only in the "
     "same-weights table, marked inferred."),
    ("`gemma4-12b-v3-q8` (int8 benchmark pass of v3)",
     "No partner: `gemma4-12b-v3-s42` has no int8 benchmark pass."),
    ("MoE (`qwen36-35b-a3b-*`)",
     "Every run trained at seed 3407. `e3-t02` and `e3-ep2-t02` vary the sampling seed at T=0.2, not the training "
     "seed. The MoE has no training-seed pair."),
    ("`qwen38-27b-modern` against `-modern-p4` (run 5 and 5b)",
     "Same seed (3407); early-stopping patience changed."),
    ("epoch twins (`gemma4-12b-v2-ep2`, `qwen36-35b-a3b-e3-ep1`/`-ep2`, `-v2-ep2`)",
     "Checkpoints of one run, not seeds."),
    ("merges (`favg`, `fties`, `fpolish`, fbranch's average) and `frestore`",
     "Weight surgery on existing runs, not seeds."),
    ("fv3's repair reports (`report__repair_v3`, `report__repair_v2_s42`)",
     "One run of each of two arms, so not a seed pair; and the repair run re-asks each task from the start."),
    ("arm-against-arm pairs (v2/v3, v3/c1, late/all, base/la)",
     "Data or targets differ, so they are the studies' contrasts, not seed pairs."),
]


# ---------------------------------------------------------------------------------------------------------
# Reading the reports


@dataclass
class Rec:
    first: bool
    final: bool
    prompt: str | None
    program: str
    measured: bool
    bench_pass: bool  # aether_doc_bench.classify_attempt(first) == "pass", a cross-check only


@dataclass
class Report:
    path: str
    tasks_basename: str | None
    held_out: bool
    model: str
    created: str
    attempts_max: int
    recs: dict[str, Rec] = field(default_factory=dict)
    order: list[str] = field(default_factory=list)


def attempt_passed(attempt: dict) -> bool:
    """As the fine-tune compare.py scripts and aether_distill.filter_failure_class count it."""
    run = attempt.get("run") or {}
    return bool(run.get("exact_stdout_match")) and run.get("returncode") == run.get("expected_returncode")


_CACHE: dict[str, Report] = {}


def load(root: pathlib.Path, rel: str, bench) -> Report:
    if rel in _CACHE:
        return _CACHE[rel]
    path = root / rel
    if not path.is_file():
        raise SystemExit(f"STOP: missing input {rel}")
    with gzip.open(path, "rt", encoding="utf-8") as handle:
        report = json.load(handle)
    tasks_file = report.get("tasks_file")
    basename = pathlib.PurePosixPath(tasks_file).name if tasks_file else None
    file_suite = path.name[: -len(".json.gz")].split("__", 1)[-1] if "__" in path.name else None
    held = (basename is None or basename in SEALED
            or (file_suite is not None and f"tasks_{file_suite}.json" in SEALED))
    dest = report["destinations"][0]
    results = dest["variants"][0]["results"]
    out = Report(rel, basename, held, str(dest.get("model")),
                 datetime.datetime.fromtimestamp(report.get("created_at_unix") or 0, datetime.UTC).strftime("%Y-%m-%d"),
                 max((len(r.get("attempts") or []) for r in results), default=0))
    for result in results:
        attempts = result.get("attempts") or []
        first = bench.first_attempt_of(result)
        measured = bool(attempts) and not bench.case_is_infra_failed(result)
        out.recs[result["task_id"]] = Rec(
            first=attempt_passed(first),
            final=any(attempt_passed(a) for a in attempts),
            # A held-out task keeps its pass bits only: no prompt or program fingerprint is taken.
            prompt=None if held else first.get("prompt_sha256"),
            program="" if held else hashlib.sha256((first.get("source_code") or "").encode("utf-8")).hexdigest(),
            measured=measured,
            bench_pass=False if held else bench.classify_attempt(first) == "pass",
        )
        out.order.append(result["task_id"])
    _CACHE[rel] = out
    return out


def merged(root: pathlib.Path, rels: list[str], bench) -> dict[str, Rec]:
    out: dict[str, Rec] = {}
    for rel in rels:
        rep = load(root, rel, bench)
        if rep.held_out:
            raise SystemExit(f"STOP: {rel} is a held-out suite and cannot enter a per-task pool")
        out.update(rep.recs)
    return out


def task_order(root: pathlib.Path, rels: list[str]) -> list[str]:
    keys: list[str] = []
    for rel in rels:
        keys += [t["id"] for t in json.loads((root / rel).read_text(encoding="utf-8"))["tasks"]]
    if len(keys) != len(set(keys)):
        raise SystemExit(f"STOP: duplicate task ids across {rels}")
    return keys


def bench_suite(root: pathlib.Path, directory: str, suite: str, bench) -> Report:
    found = sorted(p for p in (root / directory).glob(f"*__{suite}.json.gz") if not p.name.startswith("python__"))
    if len(found) != 1:
        raise SystemExit(f"STOP: expected one Aether report for {suite} in {directory}, found {len(found)}")
    rep = load(root, str(found[0].relative_to(root)), bench)
    if rep.tasks_basename != f"tasks_{suite}.json":
        raise SystemExit(f"STOP: {found[0].name} names tasks file {rep.tasks_basename}")
    return rep


# ---------------------------------------------------------------------------------------------------------
# Statistics


def sign_test(a: int, b: int) -> float:
    n, k = a + b, min(a, b)
    return min(1.0, 2 * sum(math.comb(n, i) for i in range(k + 1)) / 2 ** n) if n else 1.0


def chi2_sf(x: float, k: int) -> float:
    """P(chi-square with k degrees of freedom >= x), closed form for integer k."""
    h = x / 2
    if k % 2 == 0:
        return math.exp(-h) * sum(h ** i / math.factorial(i) for i in range(k // 2))
    total = math.erfc(math.sqrt(h))
    for i in range((k - 1) // 2):
        total += math.exp(-h) * h ** (i + 0.5) / math.gamma(i + 1.5)
    return total


def interval(diffs: list[int], resamples: int, seed: int) -> tuple[float, float, float]:
    """Paired percentile bootstrap over tasks, as the studies' compare.py scripts compute it."""
    rng = random.Random(seed)
    n = len(diffs)
    means = sorted(sum(rng.choices(diffs, k=n)) / n for _ in range(resamples))
    return sum(diffs) / n, means[int(0.025 * resamples)], means[int(0.975 * resamples) - 1]


@dataclass
class Pair:
    n: int
    pa: int
    pb: int
    a_only: int
    b_only: int
    same_program: int
    same_prompt: int
    mean: float
    low: float
    high: float

    @property
    def disc(self) -> int:
        return self.a_only + self.b_only

    @property
    def z(self) -> float:
        return (self.a_only - self.b_only) / math.sqrt(self.disc) if self.disc else 0.0

    @property
    def p(self) -> float:
        return sign_test(self.a_only, self.b_only)


def pair(a: dict[str, Rec], b: dict[str, Rec], keys: list[str], final: bool, args) -> Pair:
    keys = [k for k in keys if k in a and k in b and a[k].measured and b[k].measured]
    xa = [a[k].final if final else a[k].first for k in keys]
    xb = [b[k].final if final else b[k].first for k in keys]
    diffs = [int(x) - int(y) for x, y in zip(xa, xb)]
    mean, low, high = interval(diffs, args.resamples, args.seed) if keys else (0.0, 0.0, 0.0)
    return Pair(len(keys), sum(xa), sum(xb), diffs.count(1), diffs.count(-1),
                sum(a[k].program == b[k].program for k in keys),
                sum(a[k].prompt is not None and a[k].prompt == b[k].prompt for k in keys), mean, low, high)


def pts(x: float) -> str:
    return f"{100 * x:+.2f}"


def ci(p: Pair) -> str:
    return f"{pts(p.mean)} [{pts(p.low)}, {pts(p.high)}]"


def pval(p: float) -> str:
    return f"{p:.3f}" if p >= 0.001 else f"{p:.1e}"


def n_(x: int) -> str:
    return f"{x:,}"


# ---------------------------------------------------------------------------------------------------------
# Run-config check


def flatten(d, prefix: str = "") -> dict:
    out = {}
    if isinstance(d, dict):
        for k, v in d.items():
            out.update(flatten(v, f"{prefix}.{k}" if prefix else k))
    else:
        out[prefix] = json.dumps(d, sort_keys=True)
    return out


def config_diff(root: pathlib.Path, a: str, b: str) -> list[str]:
    fa = flatten(json.loads((root / TR / a / "run.resolved.json").read_text(encoding="utf-8")))
    fb = flatten(json.loads((root / TR / b / "run.resolved.json").read_text(encoding="utf-8")))
    keys = sorted(k for k in set(fa) | set(fb) if fa.get(k) != fb.get(k))
    return [k for k in keys if k not in NAMING_KEYS and not k.startswith(NAMING_PREFIXES)]


def seeds_of(root: pathlib.Path, run: str) -> str:
    return str(json.loads((root / TR / run / "run.resolved.json").read_text(encoding="utf-8"))["train"]["seed"])


# ---------------------------------------------------------------------------------------------------------


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--root", default=".", help="repo root (default: the current directory)")
    parser.add_argument("--resamples", type=int, default=10_000, help="bootstrap resamples (default 10,000)")
    parser.add_argument("--seed", type=int, default=42, help="bootstrap seed (default 42)")
    parser.add_argument("--date", default="2026-11-28", help="the date in the header (default 2026-11-28)")
    args = parser.parse_args()
    root = pathlib.Path(args.root).resolve()
    if not (root / "tools" / "aether_doc_bench.py").is_file():
        raise SystemExit("STOP: run from the repo root, or pass --root")
    sys.path.insert(0, str(root / "tools"))
    import aether_doc_bench as bench  # noqa: E402
    from aether_specialization_corpus_policy import SEALED_MANIFESTS  # noqa: E402
    global SEALED
    SEALED = set(SEALED_MANIFESTS)

    w = print
    w(f"# R3 step 0: the committed training-seed pairs ({args.date})")
    w()
    w("**Item:** roadmap R3, step 0 (`docs/aether_roadmap.md`, step 4): tabulate the existing pairs of fine-tune runs "
      "that differ only in training seed, to say how large seed noise is before R3 trains any.")
    w()
    w("**Reported, not deciding (roadmap step 4, class C).** Nothing here changes a reading, a target or a margin; "
      "Q25's margin is not used.")
    w()
    w("**Command** (from the repo root):")
    w()
    w("```sh")
    extra = ""
    if args.resamples != 10_000 or args.seed != 42:
        extra = f" --resamples {args.resamples} --seed {args.seed}"
    w(f"python3 results/decisions/r3_seed_pairs_step0.py{extra} > results/decisions/r3_seed_pairs_step0_{args.date}.md")
    w("```")
    w()
    w("**Inputs** (repo paths; packed reports are read, nothing is run):")
    w()
    pool_inputs = sorted({p for r in POOL_READINGS for p in r.a[1] + r.b[1]} | {r[2] for r in REPEATS}
                         | {r[4] for r in REPEATS} | set(FBRANCH.values()))
    for p in pool_inputs:
        w(f"- `{p}`")
    bench_runs = sorted({pathlib.PurePosixPath(d).parent.name for r in BENCH_READINGS for d in (r.a[1], r.b[1])})
    w(f"- `{TR}/<run>/score/*__<suite>.json.gz`, the eight benchmark suites (not `python__*`, not the smoke "
      f"suite), for each run of: {', '.join(f'`{x}`' for x in bench_runs)}")
    for o in sorted(set(LA_ORDER)):
        w(f"- `{o}` (task order only, for the bootstrap)")
    for run in sorted({r for pr in CONFIG_PAIRS.values() for r in pr}):
        w(f"- `{TR}/{run}/run.resolved.json`")
    w("- `tools/aether_doc_bench.py` (`first_attempt_of`, `case_is_infra_failed`, `classify_attempt`) and "
      "`tools/aether_specialization_corpus_policy.py` (`SEALED_MANIFESTS`)")
    w("- the READMEs and RESULTS pages named in the tables, for each session's server, precision and order")
    w()

    w("## Method")
    w()
    w("- **Pass** is a first attempt with the exact stdout and the expected return code, as the studies' "
      "`compare.py` scripts count it (`aether_distill.filter_failure_class` is None). **After repair** is any "
      "attempt passing; only the benchmark suites have repair rounds (two). The fresh pools are first attempts only.")
    w("- A task enters a pair only when both runs measured it (`case_is_infra_failed` false); the checks section "
      "counts any dropped.")
    w(f"- **A minus B** is seed A's pass rate minus seed B's on the shared tasks, in points, with a paired "
      f"percentile bootstrap over tasks ({args.resamples:,} resamples, `random.Random({args.seed})` afresh for "
      "each interval, the task order of the pool's frozen task files). The interval resamples tasks, not seeds: "
      "it says how well these tasks pin down the gap between these two sets of weights, not how a recipe's "
      "seeds spread.")
    w("- **A only / B only** are the discordant tasks of the paired 2x2 (pass/fail and fail/pass); p is the exact "
      "two-sided sign test on them, z = (A only - B only) / sqrt(A only + B only).")
    w("- **Same first program** counts tasks whose two first programs are byte-identical (compared by hash).")
    w("- Held-out suites (`SEALED_MANIFESTS`: tasks_frontier, tasks_frontier_algo, tasks_frontier_spec, "
      "tasks_sealed_toon) give pass and fail totals per suite and seed only.")
    w()

    # ---- pairs used
    w("## The pairs")
    w()
    w("Every pair below was checked from its two `run.resolved.json` files: apart from the tag, paths, container "
      "and tmux names, notes, resolve time, the repo commit at resolve time and the scoring memory wait, the "
      "configs differ only where this column says.")
    w()
    w("| pair | runs | seeds | configs differ in |")
    w("|---|---|---|---|")
    for name, (a, b) in CONFIG_PAIRS.items():
        diff = config_diff(root, a, b)
        w(f"| {name} | `{a}`, `{b}` | {seeds_of(root, a)}, {seeds_of(root, b)} | "
          f"{', '.join(f'`{d}`' for d in diff) if diff else 'nothing (same seed)'} |")
    w()
    w("Used: 12B v2, v3, c1 (with `c1-r2` as seed 3407), late; 4B base and la; the 27B's three seeds as three "
      "pairs. Rejected:")
    w()
    w("| candidate | why not a seed pair here |")
    w("|---|---|")
    for cand, why in REJECTED:
        w(f"| {cand} | {why} |")
    w()

    # fbranch evidence
    fb42 = load(root, FBRANCH["s42"], bench)
    fb3407 = load(root, FBRANCH["s3407"], bench)
    v3a = load(root, fv3("v3"), bench)
    v3b = load(root, fv3("v3_s42"), bench)
    keys = task_order(root, FV3_ORDER)

    def same(x: Report, y: Report) -> int:
        return sum(x.recs[k].program == y.recs[k].program for k in keys)

    w("**fbranch.** `training/distill/fbranch-20261108/report__filter_s42.json.gz` was served under "
      f"{'the same model name as' if fb42.model == v3b.model else 'a different model name from'} fv3's v3 seed-42 "
      f"report. Its first programs match fv3's v3 seed-42 run on {n_(same(fb42, v3b))} of {n_(len(keys))} tasks and "
      f"v3 seed 3407, the branches' trunk, on {n_(same(fb42, v3a))}. The seed-3407 branch matches its trunk on "
      f"{n_(same(fb3407, v3a))} and v3 seed 42 on {n_(same(fb3407, v3b))}; v3's own two seeds match on "
      f"{n_(same(v3a, v3b))}. A one-epoch branch of v3 cannot answer like v3's other seed on nearly every task, so "
      "that pass most likely answered with `gemma4-12b-v3-s42` (a name collision in the scoring Mac's model store), "
      "not with the seed-42 branch. fbranch's scoring script is not committed, so this is not confirmed. If it "
      "holds, the fbranch README's seed-42 branch row, and its \"64 to 58 for seed 42\" against v3, describe "
      "v3_s42; its deciding reading compared the average with the seed-3407 branch and does not use that row. "
      "Not checked further here.")
    w()

    # ---- table 1
    w("## 1. Fresh pools, first attempt")
    w()
    w("A is seed 3407 and B seed 42 in every row. Rows marked \"again\" re-read weights that an earlier row "
      "already read; they are readings of one seed pair, not more pairs.")
    w()
    w("| model | recipe | pool | session | tasks | A passed | B passed | A only | B only | discordant | "
      "same first program | A minus B, points [95%] | sign p | z |")
    w("|---|---|---|---|---:|---:|---:|---:|---:|---:|---:|---|---:|---:|")
    pool_rows: dict[str, Pair] = {}
    dropped: dict[str, int] = {}
    prompts: dict[str, tuple[int, int]] = {}
    for r in POOL_READINGS:
        order = task_order(root, r.order)
        a, b = merged(root, r.a[1], bench), merged(root, r.b[1], bench)
        missing = [k for k in order if k not in a or k not in b]
        if missing:
            raise SystemExit(f"STOP: {r.key}: {len(missing)} tasks of the pool missing from a report")
        p = pair(a, b, order, False, args)
        pool_rows[r.key] = p
        dropped[r.key] = len(order) - p.n
        prompts[r.key] = (p.same_prompt, p.n)
        pool = "fv3, 1,026" if r.order == FV3_ORDER else ("f1 to f3, 1,776" if r.order == F123_ORDER else "f1 to f3 + fv3, 2,802")
        w(f"| {r.size} | {r.recipe} | {pool} | {r.session} | {n_(p.n)} | {n_(p.pa)} | {n_(p.pb)} | {p.a_only} | "
          f"{p.b_only} | {p.disc} ({100 * p.disc / p.n:.1f}%) | {n_(p.same_program)} | {ci(p)} | {pval(p.p)} | "
          f"{p.z:+.2f} |")
    w()
    w("Sources for the sessions: `training/distill/fv3-20261105/README.md`, `training/distill/c1-20261118/README.md`, "
      "`training/training_runs/gemma4-12b-late/README.md`, `training/distill/fs42-20261105/README.md`, "
      "`training/training_runs/qwen35-4b-la/README.md`.")
    w()

    # ---- tables 2 and 3
    w("## 2. Benchmark main suites (73 tasks), first attempt and after repair")
    w()
    w("Per suite and over the four main suites. A and B are the seeds named in the pair column, in that order. "
      "No guide, T=0, one repeat, two repair rounds. How each pair was scored:")
    w()
    for r in BENCH_READINGS:
        da = sorted({bench_suite(root, r.a[1], s, bench).created for s in MAIN + HELD})
        db = sorted({bench_suite(root, r.b[1], s, bench).created for s in MAIN + HELD})
        w(f"- {r.size} {r.recipe} ({r.a[0]}, {r.b[0]}): {r.session}; reports created "
          f"{' to '.join(dict.fromkeys([da[0], da[-1]]))} and {' to '.join(dict.fromkeys([db[0], db[-1]]))}.")
    w()
    w("| model | pair (A, B) | suite | tasks | first: A | B | A only | B only | A minus B [95%] | "
      "after repair: A | B | A only | B only | A minus B [95%] |")
    w("|---|---|---|---:|---:|---:|---:|---:|---|---:|---:|---:|---:|---|")
    bench_main: dict[str, Pair] = {}
    held_rows: list[tuple[BenchReading, str, Report, Report]] = []
    bench_prompts: dict[str, tuple[int, int]] = {}
    for r in BENCH_READINGS:
        all_a: dict[str, Rec] = {}
        all_b: dict[str, Rec] = {}
        order: list[str] = []
        for suite in MAIN:
            ra, rb = bench_suite(root, r.a[1], suite, bench), bench_suite(root, r.b[1], suite, bench)
            if ra.held_out or rb.held_out:
                raise SystemExit(f"STOP: {suite} reads as held out")
            keys_s = [k for k in ra.order]
            pf, pr = pair(ra.recs, rb.recs, keys_s, False, args), pair(ra.recs, rb.recs, keys_s, True, args)
            w(f"| {r.size} | {r.recipe}: {r.a[0]}, {r.b[0]} | {suite} | {pf.n} | {pf.pa} | {pf.pb} | "
              f"{pf.a_only} | {pf.b_only} | {ci(pf)} | {pr.pa} | {pr.pb} | {pr.a_only} | {pr.b_only} | {ci(pr)} |")
            for k in keys_s:
                all_a[(suite, k)] = ra.recs[k]  # type: ignore[index]
                all_b[(suite, k)] = rb.recs[k]  # type: ignore[index]
                order.append((suite, k))  # type: ignore[arg-type]
        pf, pr = pair(all_a, all_b, order, False, args), pair(all_a, all_b, order, True, args)  # type: ignore[arg-type]
        bench_main[r.key] = pf
        bench_prompts[r.key] = (pf.same_prompt, pf.n)
        w(f"| {r.size} | {r.recipe}: {r.a[0]}, {r.b[0]} | **main** | **{pf.n}** | **{pf.pa}** | **{pf.pb}** | "
          f"**{pf.a_only}** | **{pf.b_only}** | **{ci(pf)}** | **{pr.pa}** | **{pr.pb}** | **{pr.a_only}** | "
          f"**{pr.b_only}** | **{ci(pr)}** |")
        for suite in HELD:
            ra, rb = bench_suite(root, r.a[1], suite, bench), bench_suite(root, r.b[1], suite, bench)
            if not (ra.held_out and rb.held_out):
                raise SystemExit(f"STOP: {suite} does not read as held out")
            held_rows.append((r, suite, ra, rb))
    w()
    w("Sources: `training/training_runs/gemma4-12b-v3/RESULTS.md`, `training/training_runs/gemma4-12b-v2-s42-q8/RESULTS.md`, "
      "`training/training_runs/qwen35-4b-la/README.md`, `training/training_runs/qwen38-27b-r7/RESULTS.md`.")
    w()
    w("## 3. Benchmark held-out suites (53 tasks): totals only")
    w()
    w("Pass / fail per suite and seed, first attempt and after repair. No discordance, interval or program "
      "comparison is computed for these suites.")
    w()
    w("| model | pair (A, B) | suite | tasks | A first | A after repair | B first | B after repair |")
    w("|---|---|---|---:|---|---|---|---|")
    held_total: dict[str, list[int]] = {}
    for r, suite, ra, rb in held_rows:
        def tot(rep: Report) -> tuple[int, int, int]:
            measured = [x for x in rep.recs.values() if x.measured]
            return len(measured), sum(x.first for x in measured), sum(x.final for x in measured)
        na, fa, ga = tot(ra)
        nb, fb, gb = tot(rb)
        acc = held_total.setdefault(r.key, [0, 0, 0, 0, 0, 0])
        for i, v in enumerate((na, fa, ga, nb, fb, gb)):
            acc[i] += v
        w(f"| {r.size} | {r.recipe}: {r.a[0]}, {r.b[0]} | {suite} | {na} | {fa} / {na - fa} | {ga} / {na - ga} | "
          f"{fb} / {nb - fb} | {gb} / {nb - gb} |")
        if suite == HELD[-1]:
            na, fa, ga, nb, fb, gb = held_total[r.key]
            w(f"| {r.size} | {r.recipe}: {r.a[0]}, {r.b[0]} | **held-out** | **{na}** | **{fa} / {na - fa}** | "
              f"**{ga} / {na - ga}** | **{fb} / {nb - fb}** | **{gb} / {nb - gb}** |")
    w()

    # ---- table 4
    w("## 4. For scale: one set of weights read twice (not seed pairs)")
    w()
    w("The 1,026 fv3 tasks, first attempt. This is what a second pass of the same weights moves, with the server, "
      "precision or batching that changed between the two passes; R3 asks for it beside the seed figures.")
    w()
    w("| weights | pass A | pass B | tasks | A passed | B passed | A only | B only | same pass or fail | "
      "same first program |")
    w("|---|---|---|---:|---:|---:|---:|---:|---:|---:|")
    order = task_order(root, FV3_ORDER)
    for weights, la_, pa_, lb_, pb_, inferred in REPEATS:
        p = pair(merged(root, [pa_], bench), merged(root, [pb_], bench), order, False, args)
        w(f"| {weights} | {la_} | {lb_} | {n_(p.n)} | {n_(p.pa)} | {n_(p.pb)} | {p.a_only} | {p.b_only} | "
          f"{n_(p.n - p.disc)} | {n_(p.same_program)} |")
    w()
    w("\"fv3\" is Ollama 0.40.13 on the scoring Mac; \"c1 session\" and \"late Mac\" are 0.40.17 there; \"late host\" "
      "is bf16 under vLLM on the training host. The inferred row rests on the fbranch evidence above.")
    w()

    # ---- table 5
    w("## 5. Pooled, per model size")
    w()
    w("One reading per distinct pair of weights (the rows not marked \"again\"; for v3 on the 1,026, the fv3 "
      "session's). For each pair: D = A minus B; the reshuffle SD sqrt(A only + B only) / n is the spread D would "
      "have if a seed only reshuffled which tasks pass, with no run-level shift. Mean z^2 near 1 fits that; well "
      "above 1 means the seed also moves a run's total. The run-level SD is a crude method-of-moments figure, "
      "sqrt(max(0, mean(D^2 - reshuffle^2) / 2)), the spread of one run's total about its recipe's beyond "
      "reshuffling, from k pairs and with no interval. p is P(chi-square with k degrees of freedom >= sum z^2), "
      "the chance of totals this far apart if seeds only reshuffled tasks; it assumes independent pairs, which "
      "the 27B's are not.")
    w()
    w("| model | measure | pairs (k) | tasks per pair | discordant, mean | mean abs(D), points | RMS D, points | "
      "RMS reshuffle SD, points | mean z^2 | p | run-level SD (crude), points |")
    w("|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|")

    def pooled(label: str, measure: str, rows: list[Pair], note: str = "") -> None:
        k = len(rows)
        d2 = [p.mean ** 2 for p in rows]
        r2 = [p.disc / p.n ** 2 for p in rows]
        z2 = [p.z ** 2 for p in rows]
        run_var = max(0.0, sum(x - y for x, y in zip(d2, r2)) / k / 2)
        ns = sorted({p.n for p in rows})
        w(f"| {label} | {measure}{note} | {k} | {', '.join(n_(n) for n in ns)} | "
          f"{100 * sum(p.disc / p.n for p in rows) / k:.1f}% | {100 * sum(abs(p.mean) for p in rows) / k:.2f} | "
          f"{100 * math.sqrt(sum(d2) / k):.2f} | {100 * math.sqrt(sum(r2) / k):.2f} | {sum(z2) / k:.2f} | "
          f"{pval(chi2_sf(sum(z2), k))} | {100 * math.sqrt(run_var):.2f} |")

    prim = [r for r in POOL_READINGS if r.primary]
    pooled("12B", "fv3 1,026, first attempt", [pool_rows[r.key] for r in prim if r.size == "12B" and r.order == FV3_ORDER])
    pooled("12B", "f1 to f3 1,776, first attempt", [pool_rows[r.key] for r in prim if r.order == F123_ORDER])
    pooled("4B", "2,802, first attempt", [pool_rows[r.key] for r in prim if r.size == "4B"])
    for size in ("12B", "4B", "27B"):
        rows = [bench_main[r.key] for r in BENCH_READINGS if r.primary and r.size == size]
        pooled(size, "benchmark main 73, first attempt", rows,
               " (three pairs from three runs, not independent)" if size == "27B" else "")
    w()
    w("The 12B's v2 pair is in both the 1,026 and the 1,776 lines (one pair of weights on two pools).")
    w()

    # ---- checks
    w("## Checks")
    w()
    for r in POOL_READINGS:
        same_p, n = prompts[r.key]
        da = sorted({load(root, p, bench).created for p in r.a[1]})
        db = sorted({load(root, p, bench).created for p in r.b[1]})
        w(f"- {r.size} {r.recipe}, {r.session.split(':')[0].split(' (')[0]}: {n_(n)} tasks shared, "
          f"{dropped[r.key]} dropped as unmeasured; prompts identical on {n_(same_p)}; reports created "
          f"{' to '.join(dict.fromkeys([da[0], da[-1]]))} (seed {r.a[0]}) and "
          f"{' to '.join(dict.fromkeys([db[0], db[-1]]))} (seed {r.b[0]}).")
    for r in BENCH_READINGS:
        same_p, n = bench_prompts[r.key]
        w(f"- benchmark {r.size} {r.recipe} ({r.a[0]}, {r.b[0]}): main suites' prompts identical on {same_p} of {n}.")
    mismatch = sum(rec.first != rec.bench_pass for rep in _CACHE.values() if not rep.held_out for rec in rep.recs.values())
    total = sum(len(rep.recs) for rep in _CACHE.values() if not rep.held_out)
    w(f"- Pass definition: over the {n_(total)} non-held-out first attempts read, this pass and "
      f"`aether_doc_bench.classify_attempt(...) == \"pass\"` (exact stdout only) disagree on {mismatch}.")
    reports = list(_CACHE.values())
    w(f"- {len(reports)} report files read; most attempts per task: "
      f"{max(rep.attempts_max for rep in reports if '/score/' not in rep.path)} in the fresh-pool reports, "
      f"{max(rep.attempts_max for rep in reports if '/score/' in rep.path)} in the benchmark reports.")
    w()

    # ---- limits
    w("## What each pair can and cannot show")
    w()
    w("- **One run per seed, two seeds per recipe** (three for the 27B). Each row compares two sets of weights. "
      "The interval resamples tasks, so it does not bound the recipe's seed spread; the pooled run-level SD is "
      "the only between-seed figure here and rests on two to four pairs per size.")
    w("- **The same weights, read again, are not new pairs.** v3's seeds are read four times on the 1,026 (fv3, c1, "
      "late Mac, late host) and the late seeds twice; table 4 shows how far a re-read moves on its own, which is "
      "part of every seed row's discordance too.")
    w("- **12B, fv3 1,026:** v2 and v3 were read on Ollama 0.40.13 (fv3; seed 42's v3 pass ran beside the others), "
      "c1 and late on 0.40.17, all at int8 on the scoring Mac with the 1.0 grader. Seed 3407 of c1 is the retrain "
      "`c1-r2`. The pool is the one on which v3 was chosen for publishing and on which v3's recipe read its gain.")
    w("- **12B, 1,776:** one pair (v2), two passes two days apart with the server version unrecorded, the second "
      "under unrelated load. It is the only 12B pair on a second pool.")
    w("- **4B, 2,802:** both pairs in one session on one server version at bf16; the la arm adds LoRA targets, so "
      "the two pairs are two recipes. These are the only 4B seed pairs, and R2's base runs are R3's first two "
      "seeds.")
    w("- **Benchmark main suites:** 73 tasks, each run scored when its training finished (separate sessions on "
      "the training host for the 12B and 4B; the 27B's main suites on the training host and held-out on the "
      "scoring Mac, graded on 2026-10-19-3). The 12B benchmark rows are 16-bit apart from the int8 re-read of v2, "
      "while the 1,026-task rows are int8. With 5 to 35 tasks a suite, per-suite intervals span tens of points, "
      "and on 73 tasks the reshuffle spread (table 5) is larger than any total gap these pairs show, so the "
      "benchmark cannot see a run-level seed shift of the size the fresh pools suggest.")
    w("- **27B:** three seeds (3407, 42, 2026) make three pairs that share runs. The seed also draws the 60-record "
      "stopping split, so the three runs stopped at different epochs (`training/training_runs/qwen38-27b-r7/RESULTS.md`): "
      "part of that seed effect acts through early stopping, which later recipes do not use.")
    w("- **\"Only the seed\" may include data.** Every recipe here holds 60 records out of training for eval loss "
      "(`train.eval_cases`). The la README says the same seed holds out the same 60 records, and the v3 RESULTS "
      "page says whether they differ by seed was not checked; if the seed draws them, two seeds also train on "
      "slightly different data, and that is part of every seed gap here.")
    w("- **Held-out suites** give totals only, so their seed effect cannot be split into reshuffling and shift here.")
    w("- **Not covered:** the MoE (no seed pair), Python lanes (I1's tabulation), guided boards (B3), and any "
      "difference after repair on the fresh pools (none has repair rounds for both seeds).")


SEALED: set[str] = set()

if __name__ == "__main__":
    main()
