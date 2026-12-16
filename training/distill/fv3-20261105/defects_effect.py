#!/usr/bin/env python3
"""What leaving out the tasks of known_defects.json does to every archived report that scored one of them.

    python3 training/distill/fv3-20261105/defects_effect.py            # print the table
    python3 training/distill/fv3-20261105/defects_effect.py --check    # known_defects_effect.md still holds it?

Run from the repo root. Reads every harness report (`.json`, `.json.gz`) under training/ and bench/results/ and
changes none. A pass is a first attempt with the exact output and the expected return code, as the studies count it;
a report with repair rounds gets a second row for its last attempts. A batch's own Python pass (`report__python.json.gz`
beside its task files) is not a score: those programs wrote the expected output. Prints no task id or program.
"""

from __future__ import annotations

import gzip
import json
import pathlib
import sys

sys.path.insert(0, "tools")
import aether_distill as distill  # noqa: E402

HERE = pathlib.Path(__file__).resolve().parent
ROOTS = ("training", "bench/results")
TABLE = HERE / "known_defects_effect.md"


def passed(attempt: dict) -> bool:
    run = attempt.get("run") or {}
    return bool(run.get("exact_stdout_match")) and run.get("returncode") == run.get("expected_returncode")


def rows() -> list[str]:
    # This batch's own list: later batches list defects of their own, which this table is not about.
    defects = {e["id"] for e in json.loads((HERE / distill.KNOWN_DEFECTS).read_text(encoding="utf-8"))["defects"]}
    needles = [i.encode() for i in sorted(defects)]
    distill_dir = pathlib.Path("training/distill")
    out = []
    for root in ROOTS:
        for path in sorted(p for p in pathlib.Path(root).rglob("*.json*") if p.name.endswith((".json", ".json.gz"))):
            if path.name in ("report__python.json.gz", "python.json") and path.parent.parent == distill_dir:
                continue  # the pass the expected output was frozen from
            raw = gzip.open(path, "rb").read() if path.suffix == ".gz" else path.read_bytes()
            if not any(n in raw for n in needles):
                continue
            report = json.loads(raw)
            if not isinstance(report, dict) or not isinstance(report.get("destinations"), list):
                continue  # a task file or a summary, not a harness report
            for destination in report["destinations"]:
                for variant in destination.get("variants") or []:
                    for key, language in (("results", "Aether"), ("python_baseline_results", "Python")):
                        cases = [c for c in variant.get(key) or [] if c.get("attempts")]
                        listed = [c for c in cases if c.get("task_id") in defects]
                        if not listed:
                            continue
                        takes = [("first attempt", 0)]
                        if any(len(c["attempts"]) > 1 for c in cases):
                            takes.append(("last attempt", -1))
                        for name, index in takes:
                            total = sum(passed(c["attempts"][index]) for c in cases)
                            on_listed = sum(passed(c["attempts"][index]) for c in listed)
                            out.append(f"| `{path.as_posix()}` | {language}, {name} | {len(cases)} | {total} | {len(listed)} | "
                                       f"{on_listed} | {len(cases) - len(listed)} | {total - on_listed} |")
    return out


def table() -> str:
    head = ["| report | scored | cases | passed | listed tasks in it | of those passed | cases without them | passed without them |",
            "|---|---|---|---|---|---|---|---|"]
    return "\n".join(head + rows()) + "\n"


def main() -> int:
    text = table()
    if "--check" in sys.argv[1:]:
        if text not in TABLE.read_text(encoding="utf-8"):
            print(f"STOP: {TABLE.name} does not hold the table this script prints: regenerate it")
            return 1
        print(f"{TABLE.name}: holds the table ({len(text.splitlines()) - 2} rows)")
        return 0
    print(text, end="")
    return 0


if __name__ == "__main__":
    sys.exit(main())
