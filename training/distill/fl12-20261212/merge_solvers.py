#!/usr/bin/env python3
"""Fold the two solves into aether.json, write the second solver's task list, or tally one solve by feature.

    python3 training/distill/fl12-20261212/merge_solvers.py left DIR          # after the 27B: tasks_left.json
    python3 training/distill/fl12-20261212/merge_solvers.py merge DIR         # after both: aether.json
    python3 training/distill/fl12-20261212/merge_solvers.py alone DIR REPORT  # one report's kept tasks by feature

As in `f3-20261103/merge_solvers.py`, with two changes for a feature batch. A task the guided 27B answered exactly but
without its feature's form (`aether_distill.uses_form`) also goes to the second solver, since harvest would drop it.
And the open lane may have solved every task first (the pilot did, while the scoring Mac was busy): the merge keeps
the 27B's program wherever harvest would keep it, the open lane's where only that one would be kept, and prints both
solvers' tallies by feature. The pilot's open lane ran in rounds with a stronger forms note each time
(`aether_open_v2.json`, `_v3`, on the tasks earlier rounds did not keep); its answer is the first round's that harvest
would keep. Each merged result gains `_solver`, which `harvest` copies to its pair.
"""

from __future__ import annotations

import collections
import json
import os
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[3] / "tools"))
import aether_distill as distill  # noqa: E402

BASE = "qwen3.8-27b-base+medium-guide-1.2+forms"
OPEN = "open-lane+medium-guide-1.2+forms"


def results(report: dict) -> list[dict]:
    return report["destinations"][0]["variants"][0]["results"]


def exact_attempts(result: dict) -> list[dict]:
    return [a for a in result.get("attempts") or [] if (a.get("run") or {}).get("exact_stdout_match")]


def kept(result: dict | None, task: dict) -> bool:
    """Exact, and its first exact program uses every form the task names: what harvest would keep."""
    exact = exact_attempts(result or {})
    return bool(exact) and all(distill.uses_form(f, exact[0].get("source_code") or "") for f in task.get("features") or [])


def load(path: pathlib.Path):
    return json.loads(path.read_text(encoding="utf-8"))


def feature(task: dict) -> str:
    return (task.get("features") or ["-"])[0]


def tally(tasks: dict, rows: list[dict]) -> dict:
    """Per feature: [tasks, exact, kept (exact with the form)]."""
    out = collections.defaultdict(lambda: [0, 0, 0])
    for r in rows:
        task = tasks.get(r["task_id"])
        if task is None:
            continue
        row = out[feature(task)]
        row[0] += 1
        row[1] += bool(exact_attempts(r))
        row[2] += kept(r, task)
    return dict(out)


def print_tally(name: str, rows: dict) -> None:
    total = [sum(v[i] for v in rows.values()) for i in range(3)]
    print(f"{name}: kept {total[2]} of {total[0]} (exact {total[1]})")
    for f in sorted(rows):
        n, ex, k = rows[f]
        print(f"   {f:20} {k:3} kept / {ex:3} exact / {n:3}")


def main() -> None:
    stage, batch = sys.argv[1], pathlib.Path(sys.argv[2])
    # MERGE_TASKS: the task file both solvers answered (cv1 solves tasks_asked.json, whose prompts carry the ask)
    frozen = load(batch / os.environ.get("MERGE_TASKS", "tasks_frozen.json"))
    defects = distill.known_defect_ids()  # harvest makes no pair of these, so the tallies leave them out too
    tasks = {t["id"]: t for t in frozen["tasks"] if t["id"] not in defects}
    if defects & {t["id"] for t in frozen["tasks"]}:
        print(f"left out: {len(defects & {t['id'] for t in frozen['tasks']})} tasks in known_defects.json")
    if stage == "alone":
        print_tally(sys.argv[3], tally(tasks, results(load(batch / sys.argv[3]))))
        return
    base = load(batch / "aether_base.json")
    base_rows = results(base)
    if stage == "left":
        left = [tasks[r["task_id"]] for r in base_rows if r["task_id"] in tasks and not kept(r, tasks[r["task_id"]])]
        formless = sum(1 for r in base_rows if r["task_id"] in tasks and not kept(r, tasks[r["task_id"]])
                       and exact_attempts(r))
        (batch / "tasks_left.json").write_text(json.dumps(frozen | {
            "description": "frozen tasks the guided 27B did not solve with the task's form", "tasks": left},
            indent=1, ensure_ascii=False), encoding="utf-8")
        print(f"27B kept {len(base_rows) - len(left)} of {len(base_rows)}; left for the open lane: {len(left)} "
              f"({formless} of them exact without the form)")
        return
    # The pilot's open lane ran in rounds: aether_open.json on every task, then aether_open_v2.json, v3, ... on what
    # the earlier rounds did not keep, each with a stronger forms note. A task's open-lane answer is the first round's
    # that harvest would keep, else the first round's.
    rounds = ["aether_open.json"] + sorted(p.name for p in batch.glob("aether_open_v*.json"))
    second: dict[str, tuple[dict, str]] = {}
    for name in rounds:
        for r in results(load(batch / name)):
            if r["task_id"] not in tasks:
                if r["task_id"] not in defects:
                    sys.exit(f"STOP: {name} answers {r['task_id']}, which is not frozen")
                continue
            held = second.get(r["task_id"])
            if held is None or (not kept(held[0], tasks[r["task_id"]]) and kept(r, tasks[r["task_id"]])):
                second[r["task_id"]] = (r, name)
    merged, from_open, both = [], collections.Counter(), 0
    for result in base_rows:
        task = tasks.get(result["task_id"], {})
        answer, name = second.get(result["task_id"], (None, ""))
        if kept(result, task):
            merged.append({**result, "_solver": BASE})
            both += kept(answer, task)
        elif kept(answer, task):
            merged.append({**answer, "_solver": f"{OPEN} ({name})"})
            from_open[name] += 1
        else:
            merged.append({**result, "_solver": BASE})
    print_tally("27B", tally(tasks, base_rows))
    print_tally("open lane, all rounds", tally(tasks, [a for a, _ in second.values()]))
    base["_merged_from"] = [{"report": "aether_base.json", "results": len(merged), "solver": BASE}] + [
        {"report": name, "solver": f"{OPEN} ({name})", "replaced": from_open[name]} for name in rounds]
    base["_merged_from"][1]["also_kept_where_27b_kept"] = both
    from_open = sum(from_open.values())
    base["destinations"][0]["variants"][0]["results"] = merged
    (batch / "aether.json").write_text(json.dumps(base, indent=1), encoding="utf-8")
    good = sum(kept(r, tasks.get(r["task_id"], {})) for r in merged)
    print(f"{batch.name}: {good} of {len(merged)} exact with their form, {from_open} of them the open lane's "
          f"(both kept {both})")


if __name__ == "__main__":
    main()
