#!/usr/bin/env python3
"""I8 step 0 (roadmap step 4, class C): what the archived MoE reports say about weight format.

Reported, not deciding. Run from the repo root; it prints the Markdown of
results/decisions/i8_format_step0_2026-11-28.md:

    python3 results/decisions/i8_format_step0.py > results/decisions/i8_format_step0_2026-11-28.md

Reads, per task, pass or fail, the failure class (tools/aether_doc_bench.py's
classify_attempt on first_attempt_of), the server-counted prompt tokens, the
prompt hash, and whether two first programs are byte-identical (compared as
hashes in memory). Prints counts and rates only: no task id, prompt, program or
stderr. The fep reports also hold fv3's 1,026 tasks; only the 1,776 tasks they
share with fe3 are kept, and the rest are dropped as they load. On the
benchmark, the suites in SEALED_MANIFESTS give per-suite pass and fail totals
only; only the other suites are paired task by task.

Deterministic: every interval is a paired bootstrap over tasks with its own
random.Random(seed), the method of training/distill/fep-20261118/compare.py.
"""

from __future__ import annotations

import argparse
import collections
import datetime
import gzip
import hashlib
import json
import math
import pathlib
import random
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from aether_doc_bench import classify_attempt, first_attempt_of  # noqa: E402
from aether_specialization_corpus_policy import SEALED_MANIFESTS  # noqa: E402

# The 1,776-task pool: e3 at two formats. The reference arm comes first.
POOL_ARMS = [
    ("int8", "training/distill/fep-20261118/report__filter_e3.json.gz"),
    ("mxfp4", "training/distill/fe3-20261104/report__filter.json.gz"),
]
# Same pool, same int8 session as the int8 arm, different weights: a scale, not a format arm.
OTHER_WEIGHTS = [
    ("e2 (two-epoch schedule)", "training/distill/fep-20261118/report__filter_e2.json.gz"),
    ("e3's own epoch-2 adapter", "training/distill/fep-20261118/report__filter_e3_ep2.json.gz"),
]
# Beside it, not the 1,776: the benchmark's eight suites. The reference (int8) comes first in each block.
BENCH_BLOCKS = [
    ("e3, no guide", "tuned", [
        ("int8", "training/training_runs/e3-int4-1.0-20261101/score/q8"),
        ("int4, 8-bit down projections", "training/training_runs/e3-int4-1.0-20261101/score/int4"),
        ("nvfp4", "training/training_runs/e3-int4-1.0-20261101/score/nvfp4"),
        ("mxfp4", "training/training_runs/e3-int4-1.0-20261101/score/mxfp4"),
    ]),
    ("untrained base, 1.0 medium guide", "guided", [
        ("int8", "training/training_runs/guided-base-1.0-20261031/score/moe"),
        ("mxfp4", "training/training_runs/guided-base-mxfp4-1.0-20261101/score/mxfp4"),
    ]),
]
SUITES = ["cs", "hard_nontoon", "hard_v2", "v2_pos", "frontier", "frontier_algo", "frontier_spec", "sealed_toon"]
# The only same-weights, same-format, one-session repeat of e3 in the repo: bf16 on vLLM, T=0.2, seeds 42 to 46.
AA_NEAREST = ("training/training_runs/qwen36-35b-a3b-e3-t02/score", "tuned", 5)
SCAN_DIRS = ("training", "bench/results", "results")
MOE_MARK = "35b-a3b"  # every Qwen3.6-35B-A3B model name in the reports: hosted, vLLM-served and Ollama imports
CLASSES = ["coded_error", "uncoded_error", "silent_wrong", "crash_hang", "contract_violation", "no_answer",
           "infra_failed", "not_sent"]
READMES = [
    "training/distill/fe3-20261104/README.md",
    "training/distill/fep-20261118/README.md",
    "training/training_runs/e3-int4-1.0-20261101/README.md",
    "training/training_runs/guided-base-1.0-20261031/README.md",
    "training/training_runs/guided-base-mxfp4-1.0-20261101/README.md",
]


def load(rel: str, repeats: int = 1) -> dict:
    with gzip.open(ROOT / rel, "rt", encoding="utf-8") as handle:
        report = json.load(handle)
    if len(report["destinations"]) != 1 or len(report["destinations"][0]["variants"]) != 1:
        raise SystemExit(f"STOP: {rel} has more than one destination or guide variant")
    if report["run_config"].get("repeats") != repeats:
        raise SystemExit(f"STOP: {rel} is not {repeats} repeat(s)")
    return report


def results_of(report: dict, keep: set[str] | None = None) -> dict[str, dict]:
    out = {}
    for case in report["destinations"][0]["variants"][0]["results"]:
        task = case["task_id"]
        if keep is not None and task not in keep:
            continue
        if task in out:
            raise SystemExit("STOP: a task appears twice in one report")
        out[task] = case
    return out


def digest(text: str | None) -> str:
    return hashlib.sha256((text or "").encode("utf-8")).hexdigest()


def first_pass(case: dict) -> bool:
    return classify_attempt(first_attempt_of(case)) == "pass"


def final_pass(case: dict) -> bool:
    return bool((case.get("run") or {}).get("exact_stdout_match"))


def prompt_tokens(case: dict) -> int | None:
    return ((first_attempt_of(case).get("usage") or {}).get("prompt_tokens"))


def sign_test(a: int, b: int) -> float:
    n, k = a + b, min(a, b)
    return min(1.0, 2 * sum(math.comb(n, i) for i in range(k + 1)) / 2 ** n) if n else 1.0


def interval(diffs: list[int], resamples: int, seed: int) -> tuple[float, float, float]:
    rng = random.Random(seed)
    n = len(diffs)
    means = sorted(sum(rng.choices(diffs, k=n)) / n for _ in range(resamples))
    return sum(diffs) / n, means[int(0.025 * resamples)], means[int(0.975 * resamples) - 1]


def paired(ref: dict[str, bool], arm: dict[str, bool], ids: list[str], args) -> dict:
    both = sum(1 for k in ids if ref[k] and arm[k])
    ref_only = sum(1 for k in ids if ref[k] and not arm[k])
    arm_only = sum(1 for k in ids if arm[k] and not ref[k])
    mean, low, high = interval([int(arm[k]) - int(ref[k]) for k in ids], args.resamples, args.seed)
    return {"n": len(ids), "both": both, "ref_only": ref_only, "arm_only": arm_only,
            "neither": len(ids) - both - ref_only - arm_only, "mean": mean, "low": low, "high": high,
            "p": sign_test(ref_only, arm_only), "ref": both + ref_only, "arm": both + arm_only}


def pts(x: float) -> str:
    return f"{100 * x:+.2f}"


def ci(c: dict) -> str:
    return f"{pts(c['mean'])} [{pts(c['low'])}, {pts(c['high'])}]"


def pct(a: int, n: int) -> str:
    return f"{100 * a / n:.1f}%" if n else "n/a"


def pval(p: float) -> str:
    return f"{p:.2g}" if p < 0.01 else f"{p:.2f}"


def day(report: dict) -> str:
    return datetime.datetime.fromtimestamp(report["created_at_unix"], datetime.timezone.utc).strftime("%Y-%m-%d")


def conditions(report: dict) -> dict:
    dest = report["destinations"][0]
    variant = dest["variants"][0]
    rc = report["run_config"]
    return {
        "model": dest.get("model"), "stack": dest.get("type"), "guide": variant.get("doc_name"),
        "guide_sha": (variant.get("doc_sha256") or "")[:12], "repair": rc.get("repair_attempts"),
        "seed": rc.get("seed_base"), "max_out": dest.get("max_output_tokens"), "context": dest.get("context_limit"),
        "grader": f"{report.get('aether_version')} ({(report.get('binary_sha256') or '')[:8]})",
        "template": (report.get("harness", {}).get("prompt_template", {}).get("sha256") or "")[:8],
    }


def scan(shared: set[str]) -> tuple[list[tuple[str, str]], list[tuple]]:
    """Every packed report under SCAN_DIRS whose model is the MoE: which hold the 1,776 tasks, and which conditions
    (model, stack, guide hash, task file, runner, grader binary) have more than one draw of a task."""
    holders: list[tuple[str, str]] = []
    groups: dict[tuple, dict] = {}
    for path in sorted(p for d in SCAN_DIRS for p in (ROOT / d).glob("**/*.json.gz")):
        try:
            with gzip.open(path, "rt", encoding="utf-8") as handle:
                report = json.load(handle)
        except (OSError, ValueError):
            continue
        if not isinstance(report, dict) or not isinstance(report.get("destinations"), list):
            continue
        rel = path.relative_to(ROOT).as_posix()
        for dest in report["destinations"]:
            model = str(dest.get("model") or "")
            if MOE_MARK not in model.lower():
                continue
            for variant in dest.get("variants") or []:
                results = variant.get("results") or []
                if not results:
                    continue
                ids = {r.get("task_id") for r in results}
                if ids & shared:
                    holders.append((rel if shared <= ids else rel + " (part of the 1,776 only)", model))
                key = (model, dest.get("type"), variant.get("doc_sha256"),
                       pathlib.PurePosixPath(str(report.get("tasks_file") or "")).name,
                       first_attempt_of(results[0]).get("runner"), report.get("binary_sha256"))
                g = groups.setdefault(key, {"dirs": set(), "guide": variant.get("doc_name"), "draws": collections.Counter()})
                g["dirs"].add(path.parent.relative_to(ROOT).as_posix())
                for r in results:
                    g["draws"][r.get("task_id")] += 1
    rows: dict[tuple, list[int]] = {}
    for (model, stack, _, _, _, _), g in groups.items():
        most = max(g["draws"].values())
        if most < 2:
            continue
        row = rows.setdefault((", ".join(f"`{d}`" for d in sorted(g["dirs"])), model, g["guide"]), [0, 0])
        row[0] = max(row[0], most)
        row[1] += len(g["draws"])
    return holders, sorted((k + tuple(v)) for k, v in rows.items())


def pool_section(args, out: list[str]) -> dict:
    reports = {name: load(rel) for name, rel in POOL_ARMS}
    shared = set(results_of(reports["mxfp4"]))
    if len(shared) != 1776:
        raise SystemExit(f"STOP: fe3's report holds {len(shared)} tasks, not 1,776")
    holders, repeats = scan(shared)
    expected = {rel for _, rel in POOL_ARMS + OTHER_WEIGHTS}
    if {rel for rel, _ in holders} != expected:
        raise SystemExit("STOP: the MoE reports holding the 1,776 are not the four this script reads: "
                         + ", ".join(sorted(rel for rel, _ in holders)))
    cases = {name: results_of(r, shared) for name, r in reports.items()}
    others = {name: load(rel) for name, rel in OTHER_WEIGHTS}
    cases.update({name: results_of(r, shared) for name, r in others.items()})
    for name, got in cases.items():
        if set(got) != shared:
            raise SystemExit(f"STOP: {name} does not cover the 1,776 tasks ({len(got)} of them)")
    ids = sorted(shared)
    n = len(ids)
    every = dict(reports) | others

    out.append("## 1. The reports, and which pair\n")
    out.append(f"Every MoE report in the repo holding any of the 1,776 tasks of `f1`, `f2` and `f3-20261103`: the script scans every "
               f"packed report under {', '.join(f'`{d}/`' for d in SCAN_DIRS)} whose model name contains `{MOE_MARK}` and stops "
               f"unless these four are all it finds. Each holds all 1,776.\n")
    out.append("| report | weights | format | date | answered | model | guide | repair rounds | seed | output cap | context | grader | prompt template |")
    out.append("|---|---|---|---|---:|---|---|---:|---:|---:|---:|---|---|")
    rows = [("int8", "e3", "int8", POOL_ARMS[0][1]), ("mxfp4", "e3", "mxfp4", POOL_ARMS[1][1]),
            (OTHER_WEIGHTS[0][0], "e2", "int8", OTHER_WEIGHTS[0][1]), (OTHER_WEIGHTS[1][0], "e3 at epoch 2", "int8", OTHER_WEIGHTS[1][1])]
    for key, weights, fmt, rel in rows:
        report = every[key]
        c = conditions(report)
        total = len(report["destinations"][0]["variants"][0]["results"])
        out.append(f"| `{rel}` | {weights} | {fmt} | {day(report)} | {total:,} | `{c['model']}` | {c['guide']} | {c['repair']} | {c['seed']} | "
                   f"{c['max_out']:,} | {c['context']:,} | {c['grader']} | {c['template']} |")
    prompts_same = {name: sum(1 for k in ids if first_attempt_of(cases[name][k]).get("prompt_sha256")
                              and first_attempt_of(cases[name][k]).get("prompt_sha256")
                              == first_attempt_of(cases["int8"][k]).get("prompt_sha256")) for name in cases}
    tokens_same = sum(1 for k in ids if prompt_tokens(cases["int8"][k]) == prompt_tokens(cases["mxfp4"][k]))
    out.append("")
    out.append(f"- **The pair.** Only e3 answered the 1,776 at two formats: mxfp4 in fe3 and int8 as 1,776 of fep's 2,802. Both are Ollama "
               f"imports of e3's merged bf16 export (`ollama create -q`), the same model names as the 2026-11-01 format session in "
               f"section 4; nothing in the reports records a weights digest, so \"same weights\" rests on those READMEs. Same grader binary, "
               f"prompt template, seed, output cap and context, no guide, no repair, T=0 and thinking off by the destinations: "
               f"fe3 records the destinations hash of the 2026-11-01 mxfp4 session "
               f"(`training/training_runs/e3-int4-1.0-20261101/destinations.mxfp4.json`, whose committed copy differs from it only "
               f"by the destination-id rename of 98ea5b1), and fep's `run.sh` writes the int8 one with the same settings.")
    out.append(f"- **Prompts.** The first-attempt prompt hash matches the int8 arm's on {prompts_same['mxfp4']:,} of {n:,} tasks for mxfp4, "
               f"{prompts_same[OTHER_WEIGHTS[0][0]]:,} for e2 and {prompts_same[OTHER_WEIGHTS[1][0]]:,} for e3 at epoch 2; the server's prompt "
               f"token count matches on {tokens_same:,} of {n:,} between the two formats.")
    out.append("- **What differs besides format.** The sessions are 14 days apart; the int8 pass ran on Ollama 0.40.15 "
               "(`training/distill/fep-20261118/README.md:50`), and the mxfp4 pass's server version is not recorded (a pass two days "
               "after it ran 0.40.13, `training/distill/fv3-20261105/README.md:41`). The int8 pass answered the 1,776 inside a 2,802-task "
               "file, so the case order and the server's prompt cache differ. These ride along with format in the pair below.")
    out.append("- **Kept out of the paired table:** e2 and e3's epoch-2 adapter (different weights, same format); they are section 3, "
               "a scale for how far nearby weights move these tasks, not an A/A.")
    out.append("- **Not on the 1,776, so not in the pair** (the other MoE report sets, all on the benchmark's suites): e3 at int8, int4, "
               "nvfp4 and mxfp4 (`training/training_runs/e3-int4-1.0-20261101/`) and the guided base at int8 and mxfp4 "
               "(`guided-base-1.0-20261031/`, `guided-base-mxfp4-1.0-20261101/`), tabulated apart in section 4; e3's published bf16 "
               "reports (`qwen36-35b-a3b-e3/score/tuned__*`: vLLM, grader 2026-10-21-8) and its int8 Python-lane reports "
               "(`python__*`: not Aether); the T=0.2 repeats of e3 and its epoch-2 adapter (`qwen36-35b-a3b-e3-t02/`, "
               "`qwen36-35b-a3b-e3-ep2-t02/`), used only in section 5; other adapters and runs (`qwen36-35b-a3b-v1`, `-v2`, `-v2-ep2`, "
               "`-e2`, `-e3-ep1`, `-e3-ep2`, `-smoke-a`), each at bf16 in Aether (their int8 reports are the Python lane); the "
               "untrained base at int8 with the 1.0-beta2 guide and with none (`base-qwen36-35b-a3b-int8-20261022/`, pre-1.0 "
               "grader), one format; and the untrained base's boards under `bench/results/` (format not recorded, T 0.2).\n")

    first = {name: {k: first_pass(cases[name][k]) for k in ids} for name in cases}
    out.append("## 2. e3 at two formats on the 1,776 tasks\n")
    out.append("### Per format\n")
    out.append("No repair ran in either pass, so the final count is the first-attempt count.\n")
    out.append("| e3, first attempt | passed | rate | failed | coded | uncoded | silent wrong | crash or hang | contract | no answer | infra | length caps |")
    out.append("|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|")
    for name in ("int8", "mxfp4"):
        cls = collections.Counter(classify_attempt(first_attempt_of(cases[name][k])) for k in ids)
        capped = sum(1 for k in ids if first_attempt_of(cases[name][k]).get("finish_reason") == "length")
        passed = cls["pass"]
        out.append(f"| {name} | {passed:,} | {pct(passed, n)} | {n - passed} | {cls['coded_error']} | {cls['uncoded_error']} | "
                   f"{cls['silent_wrong']} | {cls['crash_hang']} | {cls['contract_violation']} | {cls['no_answer']} | "
                   f"{cls['infra_failed'] + cls['not_sent']} | {capped} |")
    out.append("")
    out.append("Classes are `classify_attempt`'s, worst first: \"silent wrong\" exited as a success with the wrong output; \"coded\" and "
               "\"uncoded\" failed with and without a diagnostic code. The distill READMEs count coded / return code / wrong output "
               "instead, so their columns do not line up with these.\n")

    c = paired(first["int8"], first["mxfp4"], ids, args)
    same_prog = [k for k in ids if digest(first_attempt_of(cases["int8"][k]).get("source_code"))
                 == digest(first_attempt_of(cases["mxfp4"][k]).get("source_code"))]
    same_prog_disc = sum(1 for k in same_prog if first["int8"][k] != first["mxfp4"][k])
    differ = [k for k in ids if k not in set(same_prog)]
    out.append("### Paired, mxfp4 minus int8\n")
    out.append("| tasks | both pass | int8 only | mxfp4 only | both fail | discordant | mxfp4 minus int8, points [95%] | sign test p |")
    out.append("|---:|---:|---:|---:|---:|---:|---|---:|")
    out.append(f"| {n:,} | {c['both']:,} | {c['ref_only']} | {c['arm_only']} | {c['neither']} | {c['ref_only'] + c['arm_only']} "
               f"({pct(c['ref_only'] + c['arm_only'], n)}) | {ci(c)} | {pval(c['p'])} |")
    out.append("")
    where = (f"Every discordant task is among the other {len(differ):,}, where the two formats wrote different programs"
             if same_prog_disc == 0 else f"Of the other {len(differ):,}, where the two formats wrote different programs")
    out.append(f"- **Byte-identical first programs:** {len(same_prog):,} of {n:,} ({pct(len(same_prog), n)}); "
               f"{same_prog_disc} of those differ in outcome. {where}: "
               f"{pct(c['ref_only'] + c['arm_only'] - same_prog_disc, len(differ))} of them are discordant.")
    out.append(f"- Interval: paired bootstrap over tasks, {args.resamples:,} resamples, `random.Random({args.seed})`, percentile; "
               "sign test: exact two-sided binomial on the discordant tasks.\n")

    # Prompt-length strata on the server-counted prompt tokens (the int8 arm's count; section 1 says how often the two agree).
    lengths = {k: prompt_tokens(cases["int8"][k]) for k in ids}
    if any(v is None for v in lengths.values()):
        raise SystemExit("STOP: a first attempt has no server prompt-token count")
    ordered = sorted(lengths.values())
    cuts = [ordered[(len(ordered) * q) // 4] for q in (1, 2, 3)]
    bounds = [(None, cuts[0]), (cuts[0], cuts[1]), (cuts[1], cuts[2]), (cuts[2], None)]
    out.append("### By prompt length\n")
    out.append(f"Length is the first-attempt prompt's token count as the Ollama server reported it (`usage.prompt_tokens`: the model's "
               f"tokenizer over the chat-templated prompt), from the int8 pass. The strata are cut at the quartiles of the 1,776 values "
               f"({ordered[0]} to {ordered[-1]} tokens, median {ordered[len(ordered) // 2]}); ties put uneven counts in a stratum. "
               f"No prompt carries a guide, so this is the task statement's length.\n")
    out.append("| prompt tokens | tasks | int8 passed | mxfp4 passed | int8 only | mxfp4 only | mxfp4 minus int8, points [95%] | sign test p |")
    out.append("|---|---:|---:|---:|---:|---:|---|---:|")
    strata = []
    for low, high in bounds:
        sel = [k for k in ids if (low is None or lengths[k] > low) and (high is None or lengths[k] <= high)]
        label = f"up to {high}" if low is None else (f"over {low}" if high is None else f"{low + 1} to {high}")
        s = paired(first["int8"], first["mxfp4"], sel, args)
        strata.append((label, s))
        out.append(f"| {label} | {s['n']} | {s['ref']} ({pct(s['ref'], s['n'])}) | {s['arm']} ({pct(s['arm'], s['n'])}) | "
                   f"{s['ref_only']} | {s['arm_only']} | {ci(s)} | {pval(s['p'])} |")
    out.append("")

    out.append("## 3. Different weights, one format and one session (not a format comparison)\n")
    out.append("The three int8 passes of fep share a server version and a session but not weights. Their discordance with e3 is the "
               "churn between nearby fine-tunes on these tasks, a scale to read section 2's discordance against, not an A/A.\n")
    out.append("| int8, against e3 | tasks | e3 passed | other passed | e3 only | other only | discordant | other minus e3, points [95%] | sign test p | byte-identical programs |")
    out.append("|---|---:|---:|---:|---:|---:|---:|---|---:|---:|")
    scale = {}
    for name, _ in OTHER_WEIGHTS:
        s = paired(first["int8"], first[name], ids, args)
        scale[name] = s
        same = sum(1 for k in ids if digest(first_attempt_of(cases["int8"][k]).get("source_code"))
                   == digest(first_attempt_of(cases[name][k]).get("source_code")))
        out.append(f"| {name} | {n:,} | {s['ref']:,} | {s['arm']:,} | {s['ref_only']} | {s['arm_only']} | "
                   f"{s['ref_only'] + s['arm_only']} ({pct(s['ref_only'] + s['arm_only'], n)}) | {ci(s)} | {pval(s['p'])} | "
                   f"{same:,} ({pct(same, n)}) |")
    out.append("")
    return {"pair": c, "same_prog": len(same_prog), "n": n, "strata": strata, "scale": scale, "repeats": repeats,
            "scale_same": {name: sum(1 for k in ids if digest(first_attempt_of(cases["int8"][k]).get("source_code"))
                                     == digest(first_attempt_of(cases[name][k]).get("source_code"))) for name, _ in OTHER_WEIGHTS}}


def bench_section(args, out: list[str]) -> None:
    sealed = set(SEALED_MANIFESTS)
    out.append("## 4. Beside it: the benchmark's 126 tasks (not the 1,776)\n")
    out.append("The other MoE reports with one set of weights at more than one format are on the benchmark's eight suites, so they "
               "are listed here and kept apart from the pool: e3 at four formats in one session, and the untrained base with the "
               "guide at two, a day apart. Main suites (cs, hard_nontoon, hard_v2, v2_pos: 73 tasks) are paired "
               "task by task against int8; the held-out suites (`SEALED_MANIFESTS`) give pass and fail totals per suite only. "
               "Two repair rounds ran, so each cell gives first attempt and, in parentheses, after repair.\n")
    for block, prefix, arms in BENCH_BLOCKS:
        main_fa, main_fx, held, meta = {}, {}, {}, {}
        for fmt, folder in arms:
            fa, fx, totals, dates, prompts, programs = {}, {}, {}, set(), {}, {}
            for suite in SUITES:
                rel = f"{folder}/{prefix}__{suite}.json.gz"
                report = load(rel)
                dates.add(day(report))
                meta.setdefault(fmt, conditions(report))
                held_out = pathlib.PurePosixPath(report.get("tasks_file") or "").name in sealed
                cases = results_of(report)
                if held_out:
                    # Totals only: nothing per task is kept for a held-out suite.
                    totals[suite] = (len(cases), sum(first_pass(x) for x in cases.values()), sum(final_pass(x) for x in cases.values()))
                    continue
                for k, x in cases.items():
                    fa[k], fx[k] = first_pass(x), final_pass(x)
                    prompts[k] = first_attempt_of(x).get("prompt_sha256") or ""
                    programs[k] = digest(first_attempt_of(x).get("source_code"))
            main_fa[fmt], main_fx[fmt], held[fmt] = fa, fx, totals
            meta[fmt]["dates"] = ", ".join(sorted(dates))
            meta[fmt]["prompts"] = prompts
            meta[fmt]["programs"] = programs
        ref = arms[0][0]
        ids = sorted(main_fa[ref])
        for fmt, _ in arms:
            if set(main_fa[fmt]) != set(ids):
                raise SystemExit(f"STOP: {block} {fmt} does not cover the same main tasks")
        held_suites = sorted(held[ref], key=SUITES.index)
        out.append(f"### {block}\n")
        out.append("| format | date | model | guide | grader | main prompts equal to int8's | main first programs byte-identical to int8's |")
        out.append("|---|---|---|---|---|---:|---:|")
        for fmt, folder in arms:
            m = meta[fmt]
            same = sum(1 for k in ids if m["prompts"][k] == meta[ref]["prompts"][k])
            prog = "—" if fmt == ref else f"{sum(1 for k in ids if m['programs'][k] == meta[ref]['programs'][k])} of {len(ids)}"
            out.append(f"| {fmt} | {m['dates']} | `{m['model']}` | {m['guide']}{' (' + m['guide_sha'] + ')' if m['guide_sha'] else ''} | "
                       f"{m['grader']} | {same} of {len(ids)} | {prog} |")
        out.append("")
        header = "| format | main passed, of 73 | " + " | ".join(f"{s} passed / failed" for s in held_suites) + " | held-out passed, of 53 |"
        out.append(header)
        out.append("|---|---:|" + "---:|" * len(held_suites) + "---:|")
        for fmt, _ in arms:
            fa = sum(main_fa[fmt].values())
            fx = sum(main_fx[fmt].values())
            cells = []
            for s in held_suites:
                total, p1, p2 = held[fmt][s]
                cells.append(f"{p1} / {total - p1} ({p2} / {total - p2})")
            h1 = sum(held[fmt][s][1] for s in held_suites)
            h2 = sum(held[fmt][s][2] for s in held_suites)
            out.append(f"| {fmt} | {fa} ({fx}) | " + " | ".join(cells) + f" | {h1} ({h2}) |")
        out.append("")
        out.append("| main suites, against int8 | int8 only | other only | discordant | other minus int8, points [95%] | sign test p |")
        out.append("|---|---:|---:|---:|---|---:|")
        for fmt, _ in arms[1:]:
            for label, table in (("first attempt", main_fa), ("after repair", main_fx)):
                s = paired(table[ref], table[fmt], ids, args)
                out.append(f"| {fmt}, {label} | {s['ref_only']} | {s['arm_only']} | {s['ref_only'] + s['arm_only']} | {ci(s)} | {pval(s['p'])} |")
        out.append("")


def aa_section(out: list[str], repeats: list[tuple]) -> dict:
    out.append("## 5. Is there an A/A?\n")
    out.append("I8's rule reads a format cost only against an A/A: the same weights at the same format answering the same tasks "
               "again. Section 1's scan groups MoE reports by model name, stack, guide hash, task file, runner and grader binary; "
               "these groups hold more than one draw of a task:\n")
    out.append("| directories | model | guide | draws per task | tasks |")
    out.append("|---|---|---|---:|---:|")
    for dirs, model, guide, most, tasks in repeats:
        out.append(f"| {dirs} | `{model}` | {guide} | {most} | {tasks} |")
    out.append("")
    out.append("None is a T=0 repeat and none is on the 1,776. The hosted rows are the untrained base with a guide, sampled at "
               "T 0.2 with seed 42 + repeat (`bench/results/b0_20261007/README.md:31`, whose settings "
               "`bench/results/b0_openrouter_20261010/README.md:3-5` repeats). The `-t02` rows are e3 and its epoch-2 adapter at "
               "bf16 on vLLM, T=0.2, seeds 42 to 46 (`training/training_runs/qwen36-35b-a3b-e3-t02/README.md`). The nearest thing "
               "to an A/A for e3 is therefore its own T=0.2 draws: same weights, format, server and session, different seeds. "
               "Sampling at T=0.2 moves more tasks than T=0 run-to-run drift should, so this is an upper reference for an A/A, "
               "and on the benchmark's main suites only (held-out suites are not read here).\n")
    folder, prefix, draws = AA_NEAREST
    sealed = set(SEALED_MANIFESTS)
    per: dict[int, dict[str, tuple[bool, bool]]] = collections.defaultdict(dict)
    for suite in SUITES:
        report = load(f"{folder}/{prefix}__{suite}.json.gz", repeats=draws)
        if pathlib.PurePosixPath(report.get("tasks_file") or "").name in sealed:
            continue
        for case in report["destinations"][0]["variants"][0]["results"]:
            per[case["repeat_index"]][case["task_id"]] = (first_pass(case), final_pass(case))
    reps = sorted(per)
    ids = sorted(per[reps[0]])
    if len(reps) != draws or any(set(per[r]) != set(ids) for r in reps):
        raise SystemExit("STOP: the T=0.2 draws do not cover the same main tasks")
    pairs = [(a, b) for i, a in enumerate(reps) for b in reps[i + 1:]]
    out.append(f"| e3, bf16, T=0.2, main suites ({len(ids)} tasks) | passed in each of the {draws} draws | "
               f"discordant tasks between two draws, over the {len(pairs)} pairs: least / median / most |")
    out.append("|---|---|---|")
    found = {}
    for label, j in (("first attempt", 0), ("after repair", 1)):
        passes = ", ".join(str(sum(per[r][k][j] for k in ids)) for r in reps)
        disc = sorted(sum(per[a][k][j] != per[b][k][j] for k in ids) for a, b in pairs)
        mid = (disc[len(disc) // 2 - 1] + disc[len(disc) // 2]) / 2 if len(disc) % 2 == 0 else disc[len(disc) // 2]
        found[label] = (disc[0], mid, disc[-1], len(ids))
        out.append(f"| {label} | {passes} | {disc[0]} ({pct(disc[0], len(ids))}) / {mid:g} ({100 * mid / len(ids):.1f}%) / "
                   f"{disc[-1]} ({pct(disc[-1], len(ids))}) |")
    out.append("")
    return found


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--resamples", type=int, default=10_000, help="bootstrap resamples (default 10,000)")
    parser.add_argument("--seed", type=int, default=42, help="bootstrap seed, fresh for each interval (default 42)")
    parser.add_argument("--date", default="2026-11-28", help="the date in the title")
    args = parser.parse_args()

    out: list[str] = []
    out.append(f"# I8 step 0: weight format on the archived MoE reports ({args.date})\n")
    out.append("Roadmap item **I8. Format cost**, step 0 (`docs/aether_roadmap.md`, \"Inference\"), listed in step 4 (\"The first five things to do\") as "
               "\"the MoE reports sharing 1,776 tasks\".\n")
    out.append("**Reported, not deciding (roadmap step 4, class C).** The 1,776 tasks are a drafting set and fine-tune outputs: counts "
               "and rates only, no task ids, prompts, programs or stderr. Held-out benchmark suites give per-suite pass and fail "
               "totals only.\n")
    out.append("Command, from the repo root (reads only; runs no program, model or network call):\n")
    out.append("```sh\npython3 results/decisions/i8_format_step0.py > results/decisions/i8_format_step0_2026-11-28.md\n```\n")
    out.append("Inputs:\n")
    for _, rel in POOL_ARMS + OTHER_WEIGHTS:
        out.append(f"- `{rel}`")
    for _, prefix, arms in BENCH_BLOCKS:
        for _, folder in arms:
            out.append(f"- `{folder}/{prefix}__<suite>.json.gz`, eight suites")
    out.append(f"- `{AA_NEAREST[0]}/{AA_NEAREST[1]}__<suite>.json.gz`, the four main suites")
    out.append(f"- the scan of section 1: every `*.json.gz` under {', '.join(f'`{d}/`' for d in SCAN_DIRS)}")
    out.append("- `tools/aether_doc_bench.py` (`classify_attempt`, `first_attempt_of`), "
               "`tools/aether_specialization_corpus_policy.py` (`SEALED_MANIFESTS`)")
    out.append("- read for the conditions: " + ", ".join(f"`{r}`" for r in READMES) + "\n")

    found = pool_section(args, out)
    bench_section(args, out)
    aa = aa_section(out, found["repeats"])

    c, n = found["pair"], found["n"]
    disc = c["ref_only"] + c["arm_only"]
    scale_disc = [s["ref_only"] + s["arm_only"] for s in found["scale"].values()]
    lo, mid, hi, m = aa["first attempt"]
    out.append("## 6. What step 0 can and cannot show\n")
    out.append(f"- **It can show** how far e3's first attempts on these 1,776 tasks moved between its int8 and mxfp4 imports, as "
               f"archived: {disc} of {n:,} tasks ({pct(disc, n)}) changed outcome, net {pts(c['mean'])} points "
               f"[{pts(c['low'])}, {pts(c['high'])}] for mxfp4, and only {found['same_prog']:,} first programs "
               f"({pct(found['same_prog'], n)}) came out byte-identical. In one int8 session, nearby weights moved "
               f"{min(scale_disc)} to {max(scale_disc)} tasks and kept {min(found['scale_same'].values()):,} to "
               f"{max(found['scale_same'].values()):,} programs identical (section 3): the two formats, across sessions, rewrote "
               f"about as many programs as a change of weights does within one.")
    strata_neg = sum(1 for _, s in found["strata"] if s["mean"] < 0)
    strata_sep = sum(1 for _, s in found["strata"] if s["low"] > 0 or s["high"] < 0)
    means = [s["mean"] for _, s in found["strata"]]
    out.append(f"- **By prompt length** the mxfp4 difference is negative in {strata_neg} of the {len(found['strata'])} quartiles and "
               f"separable from zero in {strata_sep}, with point estimates from {pts(min(means))} to {pts(max(means))} points; "
               f"over this narrow range of lengths the strata do not show a trend.")
    out.append("- **It cannot attribute that to format.** The two passes differ also in session (14 days), server version (one "
               "unrecorded), case order and prompt cache, and nothing archived separates those from the 4-bit quantization. On the "
               "benchmark, where all four formats ran in one session, each other copy still wrote a different first program from "
               "int8 on most main tasks (section 4), so rewriting is not mainly a session effect there; whether it is the format or "
               "run-to-run drift at T=0 needs the A/A.")
    out.append(f"- **There is no A/A** (section 5): no same-weights, same-format repeat of the MoE at T=0, and none of any kind on the "
               f"1,776. The pair {'meets' if c['high'] < 0 or c['low'] > 0 else 'fails'} the first half of I8's rule (its interval "
               f"{'excludes' if c['high'] < 0 or c['low'] > 0 else 'includes'} zero); the second, discordance beyond the "
               f"A/A's, cannot be checked. e3's own T=0.2 draws on the main suites disagree on {lo} to {hi} of {m} tasks between two "
               f"draws (median {mid:g}), at a pass rate near the pool's; the pair's {pct(disc, n)} is "
               f"{'above' if disc / n > hi / m else 'within'} that range, but the task "
               f"sets, server and format differ, and T=0.2 sampling is not T=0 drift. Outside the MoE, re-asking Gemma's failed fv3 "
               f"tasks at T=0 on the same server reproduced only 79 of 134 and 85 of 163 first programs byte for byte "
               f"(`training/distill/fv3-20261105/README.md:75`), so a T=0 repeat would not read zero either.")
    out.append("- **One set of weights, two formats on the pool.** No bf16, int4 or nvfp4 pass of e3 exists on the 1,776; those formats "
               "exist only on the benchmark's 126 tasks (section 4), where 73 main tasks resolve little and the held-out suites are "
               "totals only. The published bf16 scores were served by vLLM and graded by a pre-1.0 binary (2026-10-21-8), so they "
               "are not tabulated.")
    out.append("- **First attempts only** on the pool, with no guide: prompts are task statements of a few hundred tokens, so the "
               "length strata span a narrow range and say nothing about long-context cost. The task mix is the distillation "
               "writer's, not the benchmark's. With one or two discordant tasks (section 4's mxfp4 rows) the bootstrap interval "
               "collapses onto zero at one end and means little.")
    out.append("- **Same weights is by record, not checked:** the reports carry model names, not weight digests.")
    print("\n".join(out))


if __name__ == "__main__":
    main()
