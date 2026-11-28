#!/usr/bin/env python3
"""I1 step 0 (roadmap step 4): Aether against Python, same model, on the committed python-lane boards.

Reported, not deciding (class C). Every committed report in which a model answered tasks through the harness's
python lane (`--python-baseline`, `python_baseline_results`) is paired here with an Aether arm of the same model on
the same tasks, when one exists. Pairs are read from the packed reports as recorded (each arm graded as its own run
graded it; nothing is recompiled or rerun):

    python3 results/decisions/i1_python_lane_step0.py > results/decisions/i1_python_lane_step0_2026-11-28.md

Per pair and suite, on the (task, repeat) cases both arms answered: first-attempt passes, the paired 2x2, the
difference with a paired bootstrap over tasks, pass after repair, and the silent-wrong share (the harness's
`classify_attempt`: the program exited as a success and printed the wrong thing) on first attempts and over all
attempts (KPI S). Held-out suites (SEALED_MANIFESTS) give pass and fail totals per suite and arm only.

Rates and counts only: no task id, prompt, program source or stderr is printed.
"""
from __future__ import annotations

import argparse
import collections
import glob
import gzip
import json
import pathlib
import random
import sys

REPO = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO / "tools"))
from aether_doc_bench import classify_attempt, first_attempt_of  # noqa: E402
from aether_specialization_corpus_policy import SEALED_MANIFESTS  # noqa: E402

TR = "training/training_runs"
BR = "bench/results"
FRESTORE = "training/distill/frestore-20261127"
MAIN_SUITES = ("tasks_v2_pos.json", "tasks_hard_v2.json", "tasks_hard_nontoon.json", "tasks_cs.json")
SUITE_LABEL = {
    "tasks_v2_pos.json": "v2_pos",
    "tasks_hard_v2.json": "hard_v2",
    "tasks_hard_nontoon.json": "hard_nontoon",
    "tasks_cs.json": "cs",
    "tasks_frontier.json": "frontier",
    "tasks_frontier_algo.json": "frontier_algo",
    "tasks_frontier_spec.json": "frontier_spec",
    "tasks_sealed_toon.json": "sealed_toon",
    "tasks_frozen.json": "fv3 frozen",
}
SUITE_ORDER = list(SUITE_LABEL)
SKIP_SUITES = {"smoke_tasks.json"}
NO_PROGRAM = {"no_answer", "infra_failed", "not_sent"}
UNMEASURED = {"infra_failed", "not_sent"}

T0 = "T=0, seed 42, 1 repeat, thinking off"
B0_SAMPLING = "T=0.2, seeds 42+repeat, 3 repeats"


def p(group: str, ident: str, model: str, kind: str, aether: list[str], python: list[str], aether_arm: str,
      python_arm: str, serving: str, grader: str, sampling: str, source: str, note: str = "") -> dict:
    return dict(group=group, id=ident, model=model, kind=kind, aether=aether, python=python, aether_arm=aether_arm,
                python_arm=python_arm, serving=serving, grader=grader, sampling=sampling, source=source, note=note)


def run(name: str, *globs: str) -> list[str]:
    return [f"{TR}/{name}/score/{g}" for g in globs]


# The registry. Each pair's conditions are the ones its README states; the script checks what the reports record
# (served model name, task-file hashes, output cap, seed, repeats, repairs, temperature where recorded) and prints
# any difference beside the pair.
PAIRS = [
    # -- main: the arms differ in the language (and its prompt template) only --------------------------------------
    p("main", "M1", "Gemma 4 12B", "untrained",
      run("base-gemma4-12b-int8-20261103", "aether__*.json.gz"), run("base-gemma4-12b-int8-20261103", "python__*.json.gz"),
      "no guide", "no guide", "int8 Ollama import, scoring machine, one session", "1.0 release (2026-10-30-1)",
      T0 + ", 2 repairs", f"{TR}/base-gemma4-12b-int8-20261103/README.md"),
    p("main", "M2", "Qwen3.6-35B-A3B", "untrained",
      run("base-qwen36-35b-a3b-int8-20261022", "aether__*.json.gz"),
      run("base-qwen36-35b-a3b-int8-20261022", "python__*.json.gz"),
      "no guide", "no guide", "int8 Ollama import, scoring machine, one session", "2026-10-21-8",
      T0 + ", 2 repairs", f"{TR}/base-qwen36-35b-a3b-int8-20261022/README.md"),
    p("main", "M3", "Gemma 4 12B v2 (seed 3407, first release)", "fine-tune",
      run("gemma4-12b-v2-q8", "tuned__*.json.gz"), run("gemma4-12b-v2-q8", "python__*.json.gz"),
      "no guide", "no guide", "int8 Ollama import, scoring machine, same day", "1.0 release (2026-10-30-1)",
      T0 + ", 2 repairs", f"{TR}/gemma4-12b-v2-q8/README.md"),
    p("main", "M4", "Gemma 4 12B v3 (seed 3407, published)", "fine-tune",
      run("gemma4-12b-v3-q8", "tuned__*.json.gz"), run("gemma4-12b-v3-q8", "python__*.json.gz"),
      "no guide", "no guide", "int8 Ollama import, scoring machine, same day", "1.0 release (2026-10-30-1)",
      T0 + ", 2 repairs", f"{TR}/gemma4-12b-v3-q8/README.md"),
    p("main", "M5", "Qwen3.8-27B run 6 (r6)", "fine-tune",
      run("qwen38-27b-r6", "nocard__*.json.gz", "host-d-ollama__*.json.gz"), run("qwen38-27b-r6", "python__*.json.gz"),
      "no guide", "no guide", "Ollama import, scoring machine, one night", "2026-10-18-2",
      T0 + ", 2 repairs", f"{TR}/qwen38-27b-r6/RESULTS.md",
      "main suites from the `nocard__` reports, served as the Python arm was; the vLLM `tuned__` ones are X8"),
    p("main", "M6", "Gemma 4 12B v3 (seed 3407, published)", "fine-tune",
      [f"{FRESTORE}/report__aether_v3.json.gz"], [f"{FRESTORE}/report__python_v3.json.gz"],
      "no guide", "no guide", "bf16 vLLM, training host, one session", "1.0 release, Linux build",
      "T=0, seed 42, 1 repeat, no repair", f"{FRESTORE}/README.md", "fv3's 1,026 frozen tasks"),
    p("main", "M7", "Gemma 4 12B v3, layers 0-15 restored to the base (r16)", "edited fine-tune",
      [f"{FRESTORE}/report__aether_r16.json.gz"], [f"{FRESTORE}/report__python_r16.json.gz"],
      "no guide", "no guide", "bf16 vLLM, training host, one session", "1.0 release, Linux build",
      "T=0, seed 42, 1 repeat, no repair", f"{FRESTORE}/README.md", "fv3's 1,026 frozen tasks"),
    # Held-out suites only: their main-suite Aether arm ran on another server (see group "other").
    p("main", "M8", "Qwen3.5-4B v1", "fine-tune",
      run("qwen35-4b-v1", "host-d-ollama__*.json.gz"), run("qwen35-4b-v1", "python__*.json.gz"),
      "no guide", "no guide", "bf16 Ollama, scoring machine", "2026-10-20-12", T0 + ", 2 repairs",
      f"{TR}/qwen35-4b-v1/RESULTS.md", "held-out suites only"),
    p("main", "M9", "Qwen3.8-27B run 5 (modern)", "fine-tune",
      run("qwen38-27b-modern", "host-d-ollama__*.json.gz"), run("qwen38-27b-modern", "python__*.json.gz"),
      "no guide", "no guide", "bf16 Ollama import, scoring machine", "2026-10-18-1+63e93e4", T0 + ", 2 repairs",
      f"{TR}/qwen38-27b-modern/RESULTS.md", "held-out suites only"),
    p("main", "M10", "Qwen3.8-27B run 7 (seed 3407)", "fine-tune",
      run("qwen38-27b-r7", "host-d-ollama__*.json.gz"), run("qwen38-27b-r7", "python__*.json.gz"),
      "no guide", "no guide", "Ollama import, scoring machine", "2026-10-19-3", T0 + ", 2 repairs",
      f"{TR}/qwen38-27b-r7/RESULTS.md", "held-out suites only"),
    p("main", "M11", "Qwen3.8-27B run 7, seed 42 (r7-s2)", "fine-tune",
      run("qwen38-27b-r7-s2", "host-d-ollama__*.json.gz"), run("qwen38-27b-r7-s2", "python__*.json.gz"),
      "no guide", "no guide", "Ollama import, scoring machine", "2026-10-19-3", T0 + ", 2 repairs",
      f"{TR}/qwen38-27b-r7/RESULTS.md", "held-out suites only"),
    p("main", "M12", "Qwen3.8-27B run 7, seed 2026 (r7-s3)", "fine-tune",
      run("qwen38-27b-r7-s3", "host-d-ollama__*.json.gz"), run("qwen38-27b-r7-s3", "python__*.json.gz"),
      "no guide", "no guide", "Ollama import, scoring machine", "2026-10-19-3", T0 + ", 2 repairs",
      f"{TR}/qwen38-27b-r7/RESULTS.md", "held-out suites only"),
    p("main", "M13", "Qwen3.8-27B v1", "fine-tune",
      run("qwen38-27b-v1", "host-d-ollama__*.json.gz"), run("qwen38-27b-v1", "python__*.json.gz"),
      "no guide", "no guide", "Ollama import, scoring machine", "2026-10-20-12", T0 + ", 2 repairs",
      f"{TR}/qwen38-27b-v1/RESULTS.md", "held-out suites only"),
    # -- guided: the Aether arm also has a guide in its prompt (I1's arm for a model that has not learned Aether) --
    p("guided", "G1", "Qwen3.6-35B-A3B", "untrained",
      run("base-qwen36-35b-a3b-int8-20261022", "guided__*.json.gz"),
      run("base-qwen36-35b-a3b-int8-20261022", "python__*.json.gz"),
      "1.0-beta2 medium guide (`card` in the reports)", "no guide", "int8 Ollama import, scoring machine, one session",
      "2026-10-21-8", T0 + ", 2 repairs", f"{TR}/base-qwen36-35b-a3b-int8-20261022/README.md"),
    p("guided", "G2", "Qwen3.5-4B", "untrained",
      [f"{TR}/guided-qwen35-4b-1.0-beta2/score/guided__*.json.gz"],
      [f"{TR}/base-qwen35-4b-python-20261021/score/python__*.json.gz"],
      "1.0-beta2 medium guide (`card` in the reports)", "no guide", "bf16 Ollama, scoring machine, same afternoon",
      "2026-10-20-12", T0 + ", 2 repairs", f"{TR}/guided-qwen35-4b-1.0-beta2/README.md"),
    p("guided", "G3", "Qwen3.8-27B run 5 (modern)", "fine-tune",
      run("qwen38-27b-modern", "card__*.json.gz"), run("qwen38-27b-modern", "python__*.json.gz"),
      "`docs/aether_card.md` (~1.5K tokens)", "no guide", "bf16 Ollama import, scoring machine, same day",
      "2026-10-18-1+63e93e4", T0 + ", 2 repairs", f"{TR}/qwen38-27b-modern/RESULTS.md"),
    p("guided", "G4", "Qwen3.8-27B run 6 (r6)", "fine-tune",
      run("qwen38-27b-r6", "fixit__*.json.gz"), run("qwen38-27b-r6", "python__*.json.gz"),
      "fix-it card (~250 tokens)", "no guide", "Ollama import, scoring machine, one night", "2026-10-18-2",
      T0 + ", 2 repairs", f"{TR}/qwen38-27b-r6/RESULTS.md"),
]
for gid, model, dest in (("G5", "Qwen3.6-27B (hosted, fp8)", "or-qwen36-27b"),
                         ("G6", "Qwen3.6-35B-A3B (hosted, fp8)", "or-qwen36-35b-a3b"),
                         ("G7", "Qwen3.5-9B (hosted, bf16)", "or-qwen35-9b")):
    PAIRS.append(p("guided", gid, model, "untrained",
                   [f"{BR}/b0_openrouter_20261010/B0/{dest}__*.json.gz"],
                   [f"{BR}/b0_openrouter_20261010/BP/{dest}__*.json.gz"],
                   "B0: medium guide 2026-09-05-1", "BP: no guide", "one pinned provider, fallbacks off; BP 2.3 days after B0",
                   "frozen 2026-10-06-1", B0_SAMPLING + ", 2 repairs", f"{BR}/b0_openrouter_20261010/README.md",
                   "B0 ran before the no-retry rule, BP under it (after-repair only)"))
for gid, model, dest in (("G8", "Qwen3.6-27B (hosted, fp8)", "or-qwen36-27b"),
                         ("G9", "Qwen3.6-35B-A3B (hosted, fp8)", "or-qwen36-35b-a3b"),
                         ("G10", "Qwen3.5-9B (hosted, bf16)", "or-qwen35-9b")):
    PAIRS.append(p("guided", gid, model, "untrained",
                   [f"{BR}/b0_openrouter_20261010/P0/{dest}__*.json.gz"],
                   [f"{BR}/b0_openrouter_20261010/BP/{dest}__*.json.gz"],
                   "P0: the card", "BP: no guide", "one pinned provider, fallbacks off; 7 to 8 h apart",
                   "frozen 2026-10-06-1", B0_SAMPLING + ", 2 repairs", f"{BR}/b0_openrouter_20261010/README.md"))
PAIRS += [
    p("guided", "G11", "Qwen3.5-9B (hosted, bf16)", "untrained",
      [f"{BR}/b0_openrouter_20261010/B0-small/or-qwen35-9b__*.json.gz"],
      [f"{BR}/b0_openrouter_20261010/BP/or-qwen35-9b__*.json.gz"],
      "B0-small: small guide 2026-09-05-1", "BP: no guide", "one pinned provider, fallbacks off; 18 h apart",
      "frozen 2026-10-06-1", B0_SAMPLING + ", 2 repairs", f"{BR}/b0_openrouter_20261010/README.md",
      "B0-small ran before the no-retry rule, BP under it (after-repair only)"),
    p("guided", "G12", "Devstral Small 2 (MLX 4-bit, local)", "untrained",
      [f"{BR}/b0_devstral_mlx4bit_20261011/B0/*.json.gz"], [f"{BR}/b0_devstral_mlx4bit_20261011/BP/*.json.gz"],
      "B0: medium guide 2026-09-05-1", "BP: no guide", "one weight file, checked every 3 minutes; under a day apart",
      "frozen 2026-10-06-1", B0_SAMPLING + ", 2 repairs", f"{BR}/b0_devstral_mlx4bit_20261011/README.md"),
    p("guided", "G13", "Devstral Small 2 (MLX 4-bit, local)", "untrained",
      [f"{BR}/b0_devstral_mlx4bit_20261011/P0/*.json.gz"], [f"{BR}/b0_devstral_mlx4bit_20261011/BP/*.json.gz"],
      "P0: the card", "BP: no guide", "one weight file, checked every 3 minutes; under a day apart",
      "frozen 2026-10-06-1", B0_SAMPLING + ", 2 repairs", f"{BR}/b0_devstral_mlx4bit_20261011/README.md"),
    p("guided", "G14", "Apple on-device model (AFM 3 Core Advanced)", "untrained",
      [f"{BR}/afm3_iphone18pro_20261011/board_card/afm3__tasks_v2_pos.json.gz"],
      [f"{BR}/afm3_iphone18pro_20261011/board_python/python__tasks_v2_pos.json.gz"],
      "card-v1", "no guide", "the device's own model, 8,192-token window; hours apart",
      "frozen 2026-10-06-1", B0_SAMPLING + ", 2 repairs, 2,500 output tokens",
      f"{BR}/afm3_iphone18pro_20261011/README.md"),
    # -- other: the arms differ in more than the language (and the guide) --------------------------------------
    p("other", "X1", "Qwen3.5-4B v1", "fine-tune",
      run("qwen35-4b-v1", "tuned__*.json.gz"), run("qwen35-4b-v1", "python__*.json.gz"),
      "no guide", "no guide", "Aether bf16 vLLM on the training host; Python bf16 Ollama on the scoring machine",
      "2026-10-20-12 (two builds)", T0 + ", 2 repairs", f"{TR}/qwen35-4b-v1/RESULTS.md", "serving stack"),
]
for xid, name in (("X2", "v1"), ("X3", "e2"), ("X4", "e3"), ("X5", "e3-ep1"), ("X6", "e3-ep2")):
    PAIRS.append(p("other", xid, f"Qwen3.6-35B-A3B {name}", "fine-tune",
                   run(f"qwen36-35b-a3b-{name}", "tuned__*.json.gz"), run(f"qwen36-35b-a3b-{name}", "python__*.json.gz"),
                   "no guide", "no guide",
                   "Aether bf16 vLLM on the training host; Python int8 Ollama on the scoring machine",
                   "2026-10-21-8 (two builds)", T0 + ", 2 repairs", f"{TR}/qwen36-35b-a3b-e3/RESULTS.md",
                   "serving stack and precision"))
for xid, name, grader in (("X7", "modern", "2026-10-18-1"), ("X8", "r6", "2026-10-18-2"), ("X9", "r7", "2026-10-19-3"),
                          ("X10", "r7-s2", "2026-10-19-3"), ("X11", "r7-s3", "2026-10-19-3"),
                          ("X12", "v1", "2026-10-20-12")):
    PAIRS.append(p("other", xid, f"Qwen3.8-27B {name}", "fine-tune",
                   run(f"qwen38-27b-{name}", "tuned__*.json.gz"), run(f"qwen38-27b-{name}", "python__*.json.gz"),
                   "no guide", "no guide", "Aether vLLM on the training host; Python Ollama on the scoring machine",
                   f"{grader} (two builds)", T0 + ", 2 repairs", f"{TR}/qwen38-27b-{'r7' if name.startswith('r7') else name}/RESULTS.md",
                   "serving stack"))
PAIRS += [
    # -- control: I1's control arm, the fine-tune's Aether against its untrained base in Python (weights differ by
    # design); only where both ran in the same form on the same stack.
    p("control", "K1", "Gemma 4 12B: v2 (seed 3407) in Aether, untrained base in Python", "fine-tune / untrained",
      run("gemma4-12b-v2-q8", "tuned__*.json.gz"), run("base-gemma4-12b-int8-20261103", "python__*.json.gz"),
      "no guide", "no guide", "int8 Ollama imports, scoring machine, the same day", "1.0 release (2026-10-30-1)",
      T0 + ", 2 repairs", f"{TR}/base-gemma4-12b-int8-20261103/README.md"),
    p("control", "K2", "Gemma 4 12B: v3 (published) in Aether, untrained base in Python", "fine-tune / untrained",
      run("gemma4-12b-v3-q8", "tuned__*.json.gz"), run("base-gemma4-12b-int8-20261103", "python__*.json.gz"),
      "no guide", "no guide", "int8 Ollama imports, scoring machine, 3.6 days apart", "1.0 release (2026-10-30-1)",
      T0 + ", 2 repairs", f"{TR}/gemma4-12b-v3-q8/README.md"),
    p("control", "K3", "Gemma 4 12B: v3 (published) in Aether, untrained base in Python", "fine-tune / untrained",
      [f"{FRESTORE}/report__aether_v3.json.gz"], [f"{FRESTORE}/report__python_base.json.gz"],
      "no guide", "no guide", "bf16 vLLM, training host, one session", "1.0 release, Linux build",
      "T=0, seed 42, 1 repeat, no repair", f"{FRESTORE}/README.md", "fv3's 1,026 frozen tasks"),
    p("control", "K4", "Qwen3.6-35B-A3B: e3 in Aether, untrained base in Python", "fine-tune / untrained",
      [f"{TR}/e3-int4-1.0-20261101/score/q8/tuned__*.json.gz"],
      run("base-qwen36-35b-a3b-int8-20261022", "python__*.json.gz"),
      "no guide", "no guide", "int8 Ollama imports, scoring machine, nine days apart",
      "Aether 1.0 release; Python arm's run on 2026-10-21-8", T0 + ", 2 repairs",
      f"{TR}/e3-int4-1.0-20261101/README.md"),
    p("other", "X13", "Qwen3.6-35B-A3B e3", "fine-tune",
      [f"{TR}/e3-int4-1.0-20261101/score/q8/tuned__*.json.gz"], run("qwen36-35b-a3b-e3", "python__*.json.gz"),
      "no guide", "no guide", "the same int8 Ollama import, scoring machine, nine days apart",
      "Aether 1.0 release (2026-10-30-1); Python arm's run on 2026-10-21-8", T0 + ", 2 repairs",
      f"{TR}/e3-int4-1.0-20261101/README.md", "session and grader"),
    p("other", "X14", "Gemma 4 12B", "untrained",
      [f"{TR}/guided-gemma4-12b-1.0-20261031/score/g4/guided__*.json.gz"],
      run("base-gemma4-12b-int8-20261103", "python__*.json.gz"),
      "1.0 medium guide (`card` in the reports)", "no guide",
      "Aether on Ollama's own q8_0 build; Python on the int8 import; 2.4 days apart", "1.0 release (2026-10-30-1)",
      T0 + ", 2 repairs", f"{TR}/base-gemma4-12b-int8-20261103/README.md", "guide, weight build and session"),
    p("other", "X15", "Qwen3.6-35B-A3B", "untrained",
      [f"{TR}/guided-base-1.0-20261031/score/moe/guided__*.json.gz"],
      run("base-qwen36-35b-a3b-int8-20261022", "python__*.json.gz"),
      "1.0 medium guide (`card` in the reports)", "no guide", "int8 Ollama import, scoring machine, nine days apart",
      "Aether 1.0 release; Python arm's run on 2026-10-21-8", T0 + ", 2 repairs",
      f"{TR}/base-qwen36-35b-a3b-int8-20261022/README.md", "guide, session and grader"),
]

# Committed python-lane reports with no usable Aether arm, and Aether arms passed over (no numbers are computed).
REJECTED = [
    ("`training/distill/{d1-20261016,d2-20261018,d2m-20261018,d3-20261018,d4-20261021,d5-20261031,"
     "f1-20261103,f2-20261103,f3-20261103,fv3-20261105}/report__python.json.gz`",
     "They grade nothing: each ran on its directory's `tasks.json`, in which no task has an expected output yet "
     "(freezing takes it from these programs), so their exact-match flags are not passes (at most 4 in a report). "
     "The lane is a proxy pool (`provenance.json`), and its Aether reports there answered subsets picked after "
     "the fact (another solver's misses, keyed-data tasks, a revised remainder) with a guide and two repair "
     "rounds; every other Aether report in those directories is another model. fv3's frozen tasks reach this "
     "file through M6, M7 and K3."),
    (f"`{FRESTORE}/report__python_{{base,e16,v3_late}}.json.gz`",
     "No Aether arm in that session. v3_late's Aether answers are in `training/training_runs/gemma4-12b-late/`, "
     "another session."),
    (f"`{TR}/base-qwen35-4b-python-20261021/`, as a no-guide pair",
     "The untrained 4B's no-guide Aether reading (0 on every suite, on 2026-10-19-3, per "
     "`training/training_runs/qwen35-4b-v1/RESULTS.md`) is not committed; its guided pair is G2."),
    (f"`{BR}/afm3_iphone18pro_20261011/guide_boards/*.json.gz`",
     "Draft guides; three of the four were written after reading this suite's tasks and the model's failures on "
     "them (its README's caveat). The committed card is G14."),
    (f"`{BR}/b0_20261007/`", "No python lane there; its README says hosted boards pair with "
     "`b0_openrouter_20261010/`, never with the local one."),
]


def read_report(path: str) -> dict:
    with gzip.open(path, "rt", encoding="utf-8") as f:
        return json.load(f)


def suite_of(tasks_file) -> str:
    return str(tasks_file or "").replace("\\", "/").rsplit("/", 1)[-1]


def held_out(suite: str) -> bool:
    return not suite or suite in SEALED_MANIFESTS


def case_facts(case: dict) -> dict:
    attempts = case.get("attempts") or [case]
    first = classify_attempt(first_attempt_of(case))
    classes = [classify_attempt(a) for a in attempts]
    measured = [c for c in classes if c not in UNMEASURED]
    return {
        "fa": first == "pass",
        "fx": any(c == "pass" for c in classes),
        "sw1": first == "silent_wrong",
        "noprog1": first in NO_PROGRAM,
        "sw_all": sum(1 for c in measured if c == "silent_wrong"),
        "att": len(measured),
    }


def load_arm(patterns: list[str], lane: str) -> tuple[dict, dict, list[str]]:
    """Cases keyed (suite, task, repeat) -> facts; per-suite report settings; the files read (repo-relative)."""
    key = "results" if lane == "aether" else "python_baseline_results"
    cases: dict = {}
    meta: dict = collections.defaultdict(lambda: collections.defaultdict(set))
    files = []
    for pat in patterns:
        found = sorted(glob.glob(str(REPO / pat)))
        if not found:
            raise SystemExit(f"no report matches {pat}")
        files += found
    used = []
    for path in files:
        rel = str(pathlib.Path(path).relative_to(REPO))
        d = read_report(path)
        suite = suite_of(d.get("tasks_file"))
        if suite in SKIP_SUITES:
            continue
        used.append(rel)
        rc = d.get("run_config") or {}
        m = meta[suite]
        m["tasks_sha256"].add(d.get("tasks_sha256"))
        m["aether_version"].add(d.get("aether_version"))
        m["binary"].add((d.get("binary_sha256") or "")[:12])
        m["repairs"].add(rc.get("repair_attempts"))
        m["created"].add(d.get("created_at_unix"))
        n_cases = 0
        for dest in d.get("destinations") or []:
            for v in dest.get("variants") or []:
                rows = v.get(key) or []
                if not rows:
                    continue
                m["model"].add(dest.get("model"))
                m["max_out"].add(dest.get("max_output_tokens"))
                m["seed_base"].add(dest.get("seed_base"))
                m["temperature"].add(dest.get("temperature"))
                m["doc"].add(v.get("doc_name"))
                for c in rows:
                    k = (suite, c.get("task_id"), c.get("repeat_index", 0))
                    if k in cases:
                        raise SystemExit(f"a case appears twice in the {lane} arm ({rel})")
                    cases[k] = case_facts(c)
                    n_cases += 1
        if not n_cases:
            raise SystemExit(f"{rel} holds no {lane} cases")
    return cases, meta, used


def bootstrap(per_task: list[tuple[int, int]], resamples: int, seed: int) -> tuple[float, float]:
    """95% percentile interval of 100 * sum(diff) / sum(cases), resampling tasks with all their repeats."""
    rng = random.Random(seed)
    n = len(per_task)
    diffs = [d for d, _ in per_task]
    sizes = [s for _, s in per_task]
    stats = []
    for _ in range(resamples):
        pick = [int(rng.random() * n) for _ in range(n)]
        stats.append(100.0 * sum(diffs[i] for i in pick) / sum(sizes[i] for i in pick))
    stats.sort()
    return stats[round(0.025 * (resamples - 1))], stats[round(0.975 * (resamples - 1))]


def paired_row(a: dict, py: dict, keys: list, repairs: tuple, resamples: int, seed: int) -> dict:
    per_task = collections.defaultdict(lambda: [0, 0])
    r = collections.Counter()
    for k in keys:
        fa, fp = a[k], py[k]
        r["n"] += 1
        r["a_fa"] += fa["fa"]
        r["p_fa"] += fp["fa"]
        r["both"] += fa["fa"] and fp["fa"]
        r["a_only"] += fa["fa"] and not fp["fa"]
        r["p_only"] += fp["fa"] and not fa["fa"]
        r["neither"] += not fa["fa"] and not fp["fa"]
        r["a_fx"] += fa["fx"]
        r["p_fx"] += fp["fx"]
        r["a_sw1"] += fa["sw1"]
        r["p_sw1"] += fp["sw1"]
        r["a_np"] += fa["noprog1"]
        r["p_np"] += fp["noprog1"]
        r["a_swall"] += fa["sw_all"]
        r["p_swall"] += fp["sw_all"]
        r["a_att"] += fa["att"]
        r["p_att"] += fp["att"]
        t = per_task[(k[0], k[1])]
        t[0] += int(fa["fa"]) - int(fp["fa"])
        t[1] += 1
    r["tasks"] = len(per_task)
    r["diff"] = 100.0 * (r["a_fa"] - r["p_fa"]) / r["n"] if r["n"] else 0.0
    r["ci"] = bootstrap([tuple(v) for _, v in sorted(per_task.items())], resamples, seed) if r["n"] else (0.0, 0.0)
    r["repairs"] = repairs
    return r


def pct(k: int, n: int) -> str:
    return f"{100.0 * k / n:.1f}%" if n else "-"


def fmt_pts(x: float) -> str:
    return f"{x:+.1f}"


def one(values: set):
    vals = sorted((v for v in values if v is not None), key=str)
    return vals[0] if len(vals) == 1 else (vals if vals else None)


def checks(ameta: dict, pmeta: dict, suites: list[str]) -> str:
    """What the reports record, compared between the arms over the suites in common."""
    out = []

    def gather(meta, field):
        s = set()
        for su in suites:
            s |= meta[su][field]
        return s

    am, pm = gather(ameta, "model"), gather(pmeta, "model")
    out.append("same served model" if am == pm and len(am) == 1 else "served model names differ")
    same_tasks = all(ameta[s]["tasks_sha256"] == pmeta[s]["tasks_sha256"] and len(ameta[s]["tasks_sha256"]) == 1
                     for s in suites)
    out.append("same task files" if same_tasks else "TASK FILES DIFFER")
    for field, label in (("max_out", "output cap"), ("seed_base", "seed base"), ("repairs", "repairs"),
                         ("temperature", "temperature")):
        a, b = one(gather(ameta, field)), one(gather(pmeta, field))
        if field == "temperature" and a is None and b is None:
            out.append("temperature not recorded")
            continue
        out.append(f"{label} {a}" if a == b else f"{label} {a} / {b}")
    ab, pb = gather(ameta, "binary"), gather(pmeta, "binary")
    if ab != pb:
        out.append("other grader build in the Python report")
    ca, cp = gather(ameta, "created"), gather(pmeta, "created")
    if ca and cp:
        gap = abs(min(ca) - min(cp)) / 3600.0
        out.append(f"arms began {gap:.1f} h apart")
    return "; ".join(out)


def suite_totals(arm: dict, suite: str) -> tuple[int, int, int]:
    """(cases, first-attempt passes, passes after repair) of one held-out suite: totals, nothing per task."""
    ks = [k for k in arm if k[0] == suite]
    return len(ks), sum(arm[k]["fa"] for k in ks), sum(arm[k]["fx"] for k in ks)


def suite_sort(s: str) -> tuple:
    return (SUITE_ORDER.index(s) if s in SUITE_ORDER else len(SUITE_ORDER), s)


def label(s: str) -> str:
    return SUITE_LABEL.get(s, s or "(no tasks_file)")


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--resamples", type=int, default=10000, help="bootstrap resamples per row (default 10000)")
    ap.add_argument("--seed", type=int, default=42, help="bootstrap seed, reset for every row (default 42)")
    args = ap.parse_args()

    results = []
    for pair in PAIRS:
        a, ameta, afiles = load_arm(pair["aether"], "aether")
        py, pmeta, pfiles = load_arm(pair["python"], "python")
        suites = sorted(set(ameta) & set(pmeta), key=suite_sort)
        open_suites = [s for s in suites if not held_out(s)]
        sealed = [s for s in suites if held_out(s)]
        rows = []
        for s in open_suites:
            keys = sorted(k for k in a if k[0] == s and k in py)
            unpaired = sum(1 for k in a if k[0] == s and k not in py) + sum(1 for k in py if k[0] == s and k not in a)
            reps = (one(ameta[s]["repairs"]), one(pmeta[s]["repairs"]))
            row = paired_row(a, py, keys, reps, args.resamples, args.seed)
            row["suite"], row["unpaired"] = label(s), unpaired
            rows.append(row)
        if len(open_suites) > 1:
            keys = sorted(k for k in a if k[0] in open_suites and k in py)
            reps = (one(set().union(*(ameta[s]["repairs"] for s in open_suites))),
                    one(set().union(*(pmeta[s]["repairs"] for s in open_suites))))
            row = paired_row(a, py, keys, reps, args.resamples, args.seed)
            row["suite"] = "**all " + ("main" if set(open_suites) == set(MAIN_SUITES) else "open") + "**"
            row["unpaired"] = sum(r["unpaired"] for r in rows)
            rows.append(row)
        totals = [(label(s), suite_totals(a, s), suite_totals(py, s), one(ameta[s]["repairs"]),
                   one(pmeta[s]["repairs"])) for s in sealed]
        results.append(dict(pair=pair, rows=rows, totals=totals, afiles=afiles, pfiles=pfiles,
                            check=checks(ameta, pmeta, suites)))

    by_id = {res["pair"]["id"]: res for res in results}

    def head_row(pid: str) -> dict | None:
        rows = by_id[pid]["rows"]
        return rows[-1] if rows else None

    def ci_text(r: dict) -> str:
        lo, hi = r["ci"]
        return f"{fmt_pts(r['diff'])} [{fmt_pts(lo)}, {fmt_pts(hi)}]"

    def suite_row(pid: str, name: str) -> dict | None:
        return next((r for r in by_id[pid]["rows"] if r["suite"] == name), None)

    w = print
    w("# I1 step 0: Aether against Python, same model, on the committed python-lane boards (2026-11-28)")
    w()
    w("**Reported, not deciding (roadmap step 4, class C).** Item I1, *Aether against Python, same model* "
      "(`docs/aether_roadmap.md`), starts from this step 0: every committed report in which a model answered tasks "
      "in Python through the harness's python lane, set beside an Aether arm of the same model on the same tasks. "
      "No reading here is made under Q29's margin or I1's rule.")
    w()
    w("Produced by (from the repo root):")
    w()
    w("```sh")
    w("python3 results/decisions/i1_python_lane_step0.py > results/decisions/i1_python_lane_step0_2026-11-28.md")
    w("```")
    w()
    w("The script reads the packed reports as recorded: each case keeps the grade its own run gave it, and nothing "
      "is recompiled, rerun or sent to a model. Attempts are classified with `classify_attempt` and "
      "`first_attempt_of` from `tools/aether_doc_bench.py`, the harness the python lane runs in. Held-out suites "
      "(`SEALED_MANIFESTS` in `tools/aether_specialization_corpus_policy.py`, matched on the report's "
      "`tasks_file` basename) give pass and fail totals per suite and arm only. The output carries counts and "
      "rates only: no task id, prompt, program or stderr.")
    w()
    w("## Inputs")
    w()
    w("Repo-relative globs; the `tuned__smoke` reports (the 3-task serving check) are skipped. Each pair's "
      "conditions are the ones the named README states; the last column of each conditions table is what the "
      "reports themselves record.")
    w()
    w("| pair | Aether arm | Python arm | conditions from |")
    w("|---|---|---|---|")
    for res in results:
        pr = res["pair"]
        w(f"| {pr['id']} | {'<br>'.join('`' + g + '`' for g in pr['aether'])} | "
          f"{'<br>'.join('`' + g + '`' for g in pr['python'])} | `{pr['source']}` |")
    w()
    w(f"{len(set(f for r in results for f in r['afiles'] + r['pfiles']))} distinct reports are read. Every "
      "committed report holding python-lane cases is in a pair above or under *Not paired* below.")
    w()
    w("## Tables")
    w()
    w("How they count:")
    w()
    w("- **Cases in common.** Each arm's cases are keyed by suite, task and repeat index, and a row counts the keys "
      "both arms hold (`unpaired` counts the rest; it is 0 in every row). On the three-repeat boards, repeat r of "
      "one arm is paired with repeat r of the other (the same request seed).")
    w("- **First attempt.** FA counts first attempts that printed exactly the expected stdout and exit status. "
      "*both / A only / P only / neither* is the paired 2x2 (A Aether, P Python). An empty or missing first "
      "answer is a fail, as the runs' READMEs count it; *no program* says how many first attempts ended so.")
    w(f"- **Difference.** Aether minus Python first-attempt pass rate, in points, with a 95% percentile interval "
      f"from a paired bootstrap over tasks: {args.resamples:,} resamples of the row's tasks with replacement, each "
      f"task carrying all its repeats, `random.Random({args.seed})` reset for every row. A suite of 5 to 35 tasks "
      f"gives a coarse interval; the *all* rows pool a pair's suites.")
    w("- **After repair.** FX: the first attempt or a repair round passed, as run; \"-\" where an arm ran no repair.")
    w("- **Silent-wrong.** The harness's class: the program exited as a success (the expected status, or 0) and "
      "printed the wrong thing. *SW first*: silent-wrong first attempts over cases. *S, all attempts*: "
      "silent-wrong attempts over all measured attempts, repairs included, which is KPI S's form "
      "(`docs/aether_architecture_and_rationale.md`), not its suites or guides; `infra_failed` and `not_sent` "
      "attempts measured nothing and are left out.")
    w("- **Groups.** *Main*: the arms differ only in the language and that language's prompt template, with the "
      "same weights and served form, session, sampling and repair budget, and no guide in either. *Guided*: as "
      "main, but the Aether arm carries a guide, and the board sets (G5 to G14) ran their arms hours to days apart on one pinned provider or weight file. *Control*: I1's control arm, a fine-tune's Aether against its "
      "untrained base in Python, so the weights differ by design. *Other*: the arms also differ in serving stack, "
      "precision, session or grader. Control and other give totals over the main suites only.")
    w()

    def summary_rows(group: str):
        for res in results:
            if res["pair"]["group"] != group:
                continue
            r = head_row(res["pair"]["id"])
            ho = [(an, afa, pn, pfa) for _, (an, afa, _), (pn, pfa, _), _, _ in res["totals"]]
            ho_text = (f"{sum(x[1] for x in ho)} / {sum(x[0] for x in ho)} vs {sum(x[3] for x in ho)} / "
                       f"{sum(x[2] for x in ho)}") if ho else ""
            if r is None:
                w(f"| {res['pair']['id']} | {res['pair']['model']} | held-out only | | | | | {ho_text} |")
                continue
            what = r["suite"].strip("*").replace("all ", "") + " suites" if r["suite"].startswith("**") else r["suite"]
            w(f"| {res['pair']['id']} | {res['pair']['model']} | {what}, {r['n']} cases | {r['a_fa']} vs {r['p_fa']} | "
              f"{ci_text(r)} | {pct(r['a_sw1'], r['n'])} vs {pct(r['p_sw1'], r['n'])} | "
              f"{pct(r['a_swall'], r['a_att']) if r['repairs'][0] else '-'} vs "
              f"{pct(r['p_swall'], r['p_att']) if r['repairs'][1] else '-'} | {ho_text} |")

    w("### Summary")
    w()
    w("One line per pair: its pooled open suites. Held-out: first-attempt passes over cases, Aether vs Python, "
      "summed over the held-out suites.")
    w()
    w("| pair | model | over | FA, Aether vs Python | A - P, points [95%] | SW first, A vs P | S all attempts, A vs P "
      "| held-out FA, A vs P |")
    w("|---|---|---|---|---|---|---|---|")
    for group in ("main", "guided", "control"):
        summary_rows(group)
    w()

    def conditions_table(group: str):
        w("| pair | model | kind | Aether arm | Python arm | weights and serving | grader of the Aether arm | "
          "sampling | what the reports record |")
        w("|---|---|---|---|---|---|---|---|---|")
        for res in results:
            pr = res["pair"]
            if pr["group"] != group:
                continue
            note = f"; {pr['note']}" if pr["note"] else ""
            w(f"| {pr['id']} | {pr['model']} | {pr['kind']} | {pr['aether_arm']} | {pr['python_arm']} | "
              f"{pr['serving']}{note} | {pr['grader']} | {pr['sampling']} | {res['check']} |")
        w()

    def first_table(group: str):
        w("| pair | suite | tasks | cases | Aether FA | Python FA | both / A only / P only / neither | "
          "A - P, points [95%] | unpaired |")
        w("|---|---|---:|---:|---:|---:|---|---|---:|")
        for res in results:
            if res["pair"]["group"] != group:
                continue
            for r in res["rows"]:
                w(f"| {res['pair']['id']} | {r['suite']} | {r['tasks']} | {r['n']} | {r['a_fa']} ({pct(r['a_fa'], r['n'])}) "
                  f"| {r['p_fa']} ({pct(r['p_fa'], r['n'])}) | {r['both']} / {r['a_only']} / {r['p_only']} / "
                  f"{r['neither']} | {ci_text(r)} | {r['unpaired']} |")
        w()

    def sw_table(group: str):
        w("| pair | suite | cases | Aether FX | Python FX | SW first, A | SW first, P | S all attempts, A | "
          "S all attempts, P | no program first, A / P |")
        w("|---|---|---:|---:|---:|---:|---:|---:|---:|---|")
        for res in results:
            if res["pair"]["group"] != group:
                continue
            for r in res["rows"]:
                ra, rp = r["repairs"]
                afx = f"{r['a_fx']} ({pct(r['a_fx'], r['n'])})" if ra else "-"
                pfx = f"{r['p_fx']} ({pct(r['p_fx'], r['n'])})" if rp else "-"
                asw = f"{r['a_swall']} / {r['a_att']} ({pct(r['a_swall'], r['a_att'])})" if ra else "-"
                psw = f"{r['p_swall']} / {r['p_att']} ({pct(r['p_swall'], r['p_att'])})" if rp else "-"
                w(f"| {res['pair']['id']} | {r['suite']} | {r['n']} | {afx} | {pfx} | "
                  f"{r['a_sw1']} ({pct(r['a_sw1'], r['n'])}) | {r['p_sw1']} ({pct(r['p_sw1'], r['n'])}) | "
                  f"{asw} | {psw} | {r['a_np']} / {r['p_np']} |")
        w()

    def sealed_table(group: str):
        rows = [res for res in results if res["pair"]["group"] == group and res["totals"]]
        if not rows:
            return
        w("### Held-out suites, totals only")
        w()
        w("First attempt and after repair, pass / fail, per suite and arm.")
        w()
        w("| pair | suite | Aether FA | Aether after repair | Python FA | Python after repair |")
        w("|---|---|---|---|---|---|")
        for res in rows:
            sums = [0, 0, 0, 0, 0, 0]
            for name, (an, afa, afx), (pn, pfa, pfx), ra, rp in res["totals"]:
                w(f"| {res['pair']['id']} | {name} | {afa} / {an - afa} | "
                  f"{f'{afx} / {an - afx}' if ra else '-'} | {pfa} / {pn - pfa} | "
                  f"{f'{pfx} / {pn - pfx}' if rp else '-'} |")
                for i, v in enumerate((an, afa, afx, pn, pfa, pfx)):
                    sums[i] += v
            an, afa, afx, pn, pfa, pfx = sums
            w(f"| {res['pair']['id']} | **all held-out** | {afa} / {an - afa} | {afx} / {an - afx} | "
              f"{pfa} / {pn - pfa} | {pfx} / {pn - pfx} |")
        w()

    def totals_table(group: str):
        w("| pair | cases | Aether FA | Python FA | both / A only / P only / neither | A - P, points [95%] | "
          "Aether FX | Python FX | SW first, A / P | S all attempts, A / P |")
        w("|---|---:|---:|---:|---|---|---:|---:|---|---|")
        for res in results:
            if res["pair"]["group"] != group:
                continue
            r = head_row(res["pair"]["id"])
            ra, rp = r["repairs"]
            w(f"| {res['pair']['id']} | {r['n']} | {r['a_fa']} | {r['p_fa']} | {r['both']} / {r['a_only']} / "
              f"{r['p_only']} / {r['neither']} | {ci_text(r)} | {r['a_fx'] if ra else '-'} | "
              f"{r['p_fx'] if rp else '-'} | {r['a_sw1']} / {r['p_sw1']} | "
              f"{pct(r['a_swall'], r['a_att']) if ra else '-'} / {pct(r['p_swall'], r['p_att']) if rp else '-'} |")
        w()

    w("### Main: the arms differ in the language only")
    w()
    w("M8 to M13 enter for their held-out suites only: their main-suite Aether answers were served by another "
      "stack (X1, X7, X9 to X12). M1 and M2 are untrained models with no guide, so their Aether arm measures "
      "what the model brings, which is nothing.")
    w()
    conditions_table("main")
    w("First attempts, paired:")
    w()
    first_table("main")
    w("After repair and silent-wrong:")
    w()
    sw_table("main")
    sealed_table("main")

    w("### Guided: the Aether arm also carries a guide")
    w()
    w("The guide is a second difference, so these stand apart from the main table. It is the comparison I1 names "
      "for a model that has not learned Aether: guided Aether against Python with no guide. G3 and G4 hand a "
      "fine-tune a card.")
    w()
    conditions_table("guided")
    w("First attempts, paired:")
    w()
    first_table("guided")
    w("After repair and silent-wrong:")
    w()
    sw_table("guided")
    sealed_table("guided")

    w("### Control: the fine-tune's Aether against the untrained base's Python")
    w()
    w("I1's control arm. The weights differ by design; K1, K2 and K4 also span days on one stack. Main suites "
      "(fv3's tasks for K3) only.")
    w()
    conditions_table("control")
    totals_table("control")

    w("### Other: the arms differ in more than the language")
    w()
    w("Listed for the record, not as readings of the language; main suites only (each run's RESULTS has its "
      "held-out totals). One model's serving stack alone moved it by three of 73 first attempts (run 6: 66 on "
      "vLLM, 69 on Ollama, `training/training_runs/qwen38-27b-r6/RESULTS.md`; here X8 against M5). X4 and X13 pair "
      "the same Python arm with the same fine-tune's Aether in two forms.")
    w()
    conditions_table("other")
    totals_table("other")

    w("### Not paired")
    w()
    w("| reports | why there is no pair |")
    w("|---|---|")
    for what, why in REJECTED:
        w(f"| {what} | {why} |")
    w()

    # -- what step 0 can and cannot show --------------------------------------------------------------------------
    def d(pid: str, suite: str | None = None) -> str:
        r = suite_row(pid, suite) if suite else head_row(pid)
        return ci_text(r) if r else "n/a"

    def s_pair(pid: str) -> str:
        r = head_row(pid)
        return f"{pct(r['a_swall'], r['a_att'])} against {pct(r['p_swall'], r['p_att'])}"

    w("## What step 0 can and cannot show")
    w()
    w("**What the archive holds.** Seven main pairs read the whole open part of their suites: two untrained "
      "models with no guide (M1, M2), three fine-tunes on the 73 main tasks (M3 to M5) and one fine-tune and its "
      "edit on fv3's 1,026 tasks (M6, M7). Six more give held-out totals only (M8 to M13). Fourteen pairs add a "
      "guide to the Aether arm (G1 to G14).")
    w()
    w(f"- **The fine-tunes, on the benchmark's main suites, lead in Aether:** M3 {d('M3')}, M4 {d('M4')}, M5 "
      f"{d('M5')} points. The lead sits in v2_pos and hard_v2; on cs it is {d('M3', 'cs')}, {d('M4', 'cs')} and "
      f"{d('M5', 'cs')}, and on hard_nontoon (5 tasks) M4 passes none in Aether and all five in Python. Their "
      f"Python is the fine-tuned "
      f"model's Python, which is damaged: against the untrained base's Python (K1, K2) the lead is "
      f"{d('K1')} and {d('K2')}.")
    w(f"- **On fv3's 1,026 tasks the same published weights trail in Aether:** M6 {d('M6')}, and the edited "
      f"weights M7 {d('M7')}; against the base's Python (K3) {d('K3')}. These are the only large paired pools, "
      "and they read the other way from the benchmark.")
    tilt_sw = sum(suite_row(pid, s)["p_swall"] for pid in ("M3", "M4", "M5") for s in ("v2_pos", "hard_v2"))
    all_sw = sum(head_row(pid)["p_swall"] for pid in ("M3", "M4", "M5"))

    def sw1(pid: str) -> str:
        r = head_row(pid)
        return f"{pct(r['a_sw1'], r['n'])} against {pct(r['p_sw1'], r['n'])}"

    w(f"- **Silent-wrong.** Over all attempts the fine-tunes' Python is silent-wrong more often than their Aether "
      f"on the main suites (M3 {s_pair('M3')}, M4 {s_pair('M4')}, M5 {s_pair('M5')}, Aether first); {tilt_sw} of "
      f"those {all_sw} Python attempts are on v2_pos and hard_v2. Against the base's Python the gap narrows or "
      f"turns (K1 {s_pair('K1')}, K2 {s_pair('K2')}). On fv3's tasks, first attempts only, Aether is the more "
      f"often silent-wrong: M6 {sw1('M6')}, M7 {sw1('M7')}, K3 {sw1('K3')}.")
    cs = [suite_row(res["pair"]["id"], "cs") for res in results if res["pair"]["group"] == "guided"]
    cs = [r for r in cs if r]
    behind = sum(1 for r in cs if r["ci"][1] < 0)
    ahead = sum(1 for r in cs if r["ci"][0] > 0)
    g6 = head_row("G6")
    w(f"- **Guided, untrained.** With the medium guide the hosted MoE leads (G6 {d('G6')}), though its Python ends "
      f"{g6['p_np']} of {g6['n']} first attempts with no program; the hosted 27B's lead reaches zero (G5 {d('G5')}). "
      f"The hosted 9B and the local models do not separate with the medium or small guide (G2, G7, G11, G12), and "
      f"the untrained MoE at int8 on the scoring machine trails to the edge of zero (G1 {d('G1')}). The card "
      f"trails in G8, G10, G13 and G14 and does not separate in G9. On cs, the suite the boards' READMEs call the "
      f"clean comparison, the interval is below zero in {behind} of {len(cs)} guided pairs and above it in {ahead}.")
    w()
    w("**What it cannot show.**")
    w()
    w("- **No reading under I1's rule.** Q29's margin and oracle are not applied, there is no task-clustered "
      "non-inferiority bound across models, and these tasks were not drawn from B5's pool.")
    w("- **The tasks are not neutral.** The benchmark's tasks were written for Aether: by the boards' READMEs "
      "(`bench/results/b0_devstral_mlx4bit_20261011/README.md`, `bench/results/afm3_iphone18pro_20261011/README.md`), "
      "11 of v2_pos's 35 tasks and the hard_v2 suite ask for Aether-only features (module files, the JSON and "
      "memory-stream calls, contracts), which tilts those suites toward Aether. No committed script marks those "
      "tasks, so this file does not split them out; cs is the suite the READMEs treat as neutral. fv3's tasks are "
      "also Aether-written, but their expected outputs come from Python programs (agreed when the tasks were "
      "frozen; `tasks_frozen.json` describes them as the independent Python program's stdout), which may tilt the "
      "other way.")
    w("- **Seeds and repeats.** Every fine-tune pair is one training seed (I1 asks for two) and one pass at T=0. "
      "Generation at T=0 is not fully reproducible across sessions: one set of weights changed pass or fail on 22 "
      "of 1,026 tasks between two sessions on one setup (`training/distill/frestore-20261127/README.md`). The "
      "three-repeat boards' repeats are not independent (on the phone board they are nearly the same program, its "
      "README says), so their effective sample is nearer the task count than the case count.")
    w("- **Forms and stacks.** The main pairs span int8 and bf16 Ollama imports and bf16 vLLM. The fine-tunes' "
      "published Aether scores mostly come from vLLM and their Python from Ollama (X1 to X12); those pairs differ "
      "in serving as well as language and are not read here.")
    w("- **Held-out suites** enter as totals only; no paired difference or silent-wrong split is drawn from them.")
    w("- **Classes as recorded.** Each case keeps its own run's grade, by the grader of its day; nothing is "
      "replayed on today's binary, so a later language fix does not reach these Aether arms.")
    w()
    w("**So** the archive shows a same-model, same-stack lead for no-guide Aether over the fine-tunes' own Python "
      "on the benchmark's main suites, with less silent-wrong, mostly on suites that favour Aether; against the "
      "untrained base's Python that lead is not resolved (K1, K2); and on the one large Aether-written pool, whose "
      "oracle is Python, the published fine-tune is behind in Aether against both its own Python and the base's "
      "(M6, K3). It does not settle I1: that waits on a neutral pool, Q29's oracle and margin, two training seeds "
      "and the base-in-Python control run in the same session.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
