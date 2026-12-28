#!/usr/bin/env python3
"""Prompts for depth distillation (depth_distill.py): pool tasks as the board asks them, no guide.

Takes frozen task files, drops the named tasks and any task whose statement is also in an
--exclude-tasks file (the held-out tests), de-duplicates by statement, shuffles with --seed and
writes one {"id", "prompt", "split"} a line; the first --held of them are split "held". Only the
prompt is written: the method uses no reference answer. With --check-report, every task in that
harness report must render to the prompt hash recorded there.
"""

import argparse
import gzip
import json
import pathlib
import random
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[4]
sys.path.insert(0, str(ROOT / "tools"))
import aether_doc_bench as bench  # noqa: E402


def norm(text: str) -> str:
    return re.sub(r"\s+", " ", text).strip().lower()


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--tasks", action="append", required=True)
    ap.add_argument("--exclude-tasks", action="append", default=[])
    ap.add_argument("--drop-ids", default="", help="comma-separated ids to leave out (known defects)")
    ap.add_argument("--check-report", action="append", default=[])
    ap.add_argument("--held", type=int, default=48)
    ap.add_argument("--seed", type=int, default=42)
    ap.add_argument("--output", required=True)
    a = ap.parse_args()

    held_out = {norm(t["prompt"]) for p in a.exclude_tasks for t in json.load(open(p))["tasks"] if t.get("prompt")}
    drop = {x for x in a.drop_ids.split(",") if x}
    want = {}
    for p in a.check_report:
        for d in json.load(gzip.open(p))["destinations"]:
            for r in d["variants"][0]["results"]:
                want[r["task_id"]] = r["prompt_sha256"]
    rows, seen, excluded, dup, checked = [], set(), 0, 0, 0
    for p in a.tasks:
        for t in bench.load_tasks(pathlib.Path(p)):
            text, key = bench.build_prompt("none", "", t), norm(t.prompt)
            if t.task_id in want:
                if bench.sha256_text(text) != want[t.task_id]:
                    raise SystemExit(f"{t.task_id}: this prompt is not the one the report was run with")
                checked += 1
            if t.task_id in drop:
                continue
            if key in held_out:
                excluded += 1
            elif key in seen:
                dup += 1
            else:
                seen.add(key)
                rows.append({"id": t.task_id, "prompt": text})
    random.Random(a.seed).shuffle(rows)
    with open(a.output, "w", encoding="utf-8") as fh:
        for i, r in enumerate(rows):
            fh.write(json.dumps({**r, "split": "held" if i < a.held else "train"}, ensure_ascii=False) + "\n")
    print(f"{len(rows)} prompts ({a.held} held), {checked} matched a report's prompt hash, "
          f"{len(drop)} ids dropped, {excluded} in a held-out test, {dup} duplicates")
    return 0


if __name__ == "__main__":
    sys.exit(main())
