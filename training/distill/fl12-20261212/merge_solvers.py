#!/usr/bin/env python3
"""Fold the two solves into aether.json, and write the second solver's task list.

    python3 training/distill/fl12-20261212/merge_solvers.py left DIR    # after the 27B: tasks_left.json
    python3 training/distill/fl12-20261212/merge_solvers.py merge DIR   # after the open lane: aether.json

As in `f3-20261103/merge_solvers.py`, with one change for a feature batch: a task the guided 27B answered exactly but
without its feature's form (`aether_distill.uses_form`) also goes to the second solver, since harvest would drop it.
Each merged result gains `_solver`, which `harvest` copies to its pair.
"""

from __future__ import annotations

import json
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[3] / "tools"))
import aether_distill as distill  # noqa: E402

BASE = "qwen3.8-27b-base+medium-guide-1.2+forms"
OPEN = "open-lane+medium-guide-1.2+forms"


def results(report: dict) -> list[dict]:
    return report["destinations"][0]["variants"][0]["results"]


def kept(result: dict, task: dict) -> bool:
    """Exact, and its first exact program uses every form the task names: what harvest would keep."""
    exact = [a for a in result.get("attempts") or [] if (a.get("run") or {}).get("exact_stdout_match")]
    return bool(exact) and all(distill.uses_form(f, exact[0].get("source_code") or "") for f in task.get("features") or [])


def load(path: pathlib.Path):
    return json.loads(path.read_text(encoding="utf-8"))


def main() -> None:
    stage, batch = sys.argv[1], pathlib.Path(sys.argv[2])
    frozen = load(batch / "tasks_frozen.json")
    tasks = {t["id"]: t for t in frozen["tasks"]}
    base = load(batch / "aether_base.json")
    if stage == "left":
        left = [tasks[r["task_id"]] for r in results(base) if r["task_id"] in tasks and not kept(r, tasks[r["task_id"]])]
        formless = sum(1 for r in results(base) if r["task_id"] in tasks and not kept(r, tasks[r["task_id"]])
                       and any((a.get("run") or {}).get("exact_stdout_match") for a in r.get("attempts") or []))
        (batch / "tasks_left.json").write_text(json.dumps(frozen | {
            "description": "frozen tasks the guided 27B did not solve with the task's form", "tasks": left},
            indent=1, ensure_ascii=False), encoding="utf-8")
        print(f"27B kept {len(results(base)) - len(left)} of {len(results(base))}; left for the open lane: {len(left)} "
              f"({formless} of them exact without the form)")
        return
    second = {r["task_id"]: r for r in results(load(batch / "aether_open.json"))}
    left = {t["id"] for t in load(batch / "tasks_left.json")["tasks"]}
    if set(second) - left:
        sys.exit(f"STOP: the open lane answered {len(set(second) - left)} tasks that were not left to it")
    merged, replaced = [], 0
    for result in results(base):
        answer = second.get(result["task_id"])
        task = tasks.get(result["task_id"], {})
        if answer is not None and kept(answer, task):
            merged.append({**answer, "_solver": OPEN})
            replaced += 1
        else:
            merged.append({**result, "_solver": BASE})
    base["_merged_from"] = [{"report": "aether_base.json", "results": len(merged), "solver": BASE},
                            {"report": "aether_open.json", "results": len(second), "solver": OPEN,
                             "replaced": replaced}]
    base["destinations"][0]["variants"][0]["results"] = merged
    (batch / "aether.json").write_text(json.dumps(base, indent=1), encoding="utf-8")
    good = sum(kept(r, tasks.get(r["task_id"], {})) for r in merged)
    print(f"{batch.name}: {good} of {len(merged)} exact with their form, {replaced} of them the open lane's")


if __name__ == "__main__":
    main()
