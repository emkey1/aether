#!/usr/bin/env python3
"""1.01 against main of 2026-12-02, paired by model, guide, suite, repeat and task.

    python3 bench/results/ver_ab_20261202/analyze_ver_ab.py

FA is the first try, FX after the repair rounds. Only units that both arms
finished are paired. The intervals are 95% bootstrap intervals over tasks."""
import collections
import glob
import gzip
import json
import os
import random
import re

HERE = os.path.dirname(os.path.abspath(__file__))
PAT = re.compile(r"((?:or|local)-[^_]+)__(tasks_\w+?)__r(\d)__(old|new)\.json\.gz$")
FINISHED = ("or-claude-haiku-55", "or-deepseek-v41-flash", "or-gemma4-26b", "or-gpt-oss-120b",
            "or-mistral-small-32")
rows = collections.defaultdict(dict)
harness = [0, 0]
for f in sorted(glob.glob(os.path.join(HERE, "*.json.gz"))):
    m = PAT.search(os.path.basename(f))
    if not m:
        continue
    model, suite, rep, arm = m.group(1), m.group(2), int(m.group(3)), m.group(4)
    with gzip.open(f, "rt", encoding="utf-8") as fh:
        d = json.load(fh)
    for v in d["destinations"][0]["variants"]:
        harness[0] += v["summary"]["first_attempt_exact"]
        harness[1] += v["summary"]["final_exact"]
        for c in v["results"]:
            good = [bool((x.get("run") or {}).get("exact_stdout_match")) and
                    x["run"].get("returncode") == x["run"].get("expected_returncode", 0)
                    for x in c.get("attempts") or []]
            rows[(model, v["doc_name"], suite, rep, c["task_id"])][arm] = (
                bool(good and good[0]), bool(good and good[-1]))
pairs = {k: v for k, v in rows.items() if len(v) == 2}
print("check: the harness counts FA %d FX %d, this script FA %d FX %d" % (
    harness[0], harness[1], sum(v[a][0] for v in rows.values() for a in v),
    sum(v[a][1] for v in rows.values() for a in v)))
rnd = random.Random(1)


def report(name, sel):
    keys = [k for k in pairs if sel(k)]
    if not keys:
        return
    n = len(keys)
    out = []
    for idx, label in ((0, "FA"), (1, "FX")):
        o = sum(pairs[k]["old"][idx] for k in keys)
        w = sum(pairs[k]["new"][idx] for k in keys)
        by = collections.defaultdict(list)
        for k in keys:
            by[(k[2], k[4])].append(pairs[k]["new"][idx] - pairs[k]["old"][idx])
        groups = list(by.values())
        bs = []
        for _ in range(2000):
            s = [x for g in (groups[rnd.randrange(len(groups))] for _ in groups) for x in g]
            bs.append(100.0 * sum(s) / len(s))
        bs.sort()
        out.append("%s %d -> %d (%.1f%% -> %.1f%%, %+.2f [%+.2f, %+.2f])" % (
            label, o, w, 100 * o / n, 100 * w / n, 100 * (w - o) / n, bs[50], bs[1949]))
    print("%-38s n=%-5d %s   %s" % (name, n, out[0], out[1]))


for m in sorted({k[0] for k in pairs}):
    report(m, lambda k: k[0] == m)
    for doc in sorted({k[1] for k in pairs}):
        report("  %s" % doc, lambda k: k[0] == m and k[1] == doc)
report("the five finished hosted models", lambda k: k[0] in FINISHED)
for doc in sorted({k[1] for k in pairs}):
    report("  %s" % doc, lambda k: k[0] in FINISHED and k[1] == doc)
