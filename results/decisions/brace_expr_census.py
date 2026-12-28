#!/usr/bin/env python3
"""Census of the FMT-001 warning for an expression in the braces of a text (2026-12-28).

    python3 results/decisions/brace_expr_census.py --old OLD --new NEW [--workers 8] [--root .]

Compiles every distinct program of the D127 to D150 census (archived attempts, the replay set, the examples, the
training answers) with the binary before the change and the one after. A program one compiles and the other
refuses is listed: a warning must change neither. Each program whose FMT-001 lines differ is listed with them, and
run when it compiles, to see whether the braces the warning names were really printed.
"""
import argparse
import collections
import concurrent.futures as cf
import os
import re
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from campaign_d127_d150_census import run, sources  # noqa: E402

WARN = re.compile(r":(\d+): warning: \[FMT-001\] [^`]*`([^`]*)`[^\n]*\n(hint: [^\n]*)")


def one(args, item):
    sha, src, origin, exact = item
    with tempfile.TemporaryDirectory(prefix="b_") as d:
        with open(os.path.join(d, "p.aether"), "w", encoding="utf-8") as fh:
            fh.write(src)
        old = run([args.old, "--no-cache", "--no-run", "p.aether"], d)
        new = run([args.new, "--no-cache", "--no-run", "p.aether"], d)
        a, b = WARN.findall(old[2]), WARN.findall(new[2])
        ran = run([args.new, "--no-cache", "p.aether"], d) if a != b and new[0] == 0 else None
    return {"sha": sha, "origin": origin, "exact": exact, "old": old, "new": new, "a": a, "b": b, "ran": ran}


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--old", required=True)
    ap.add_argument("--new", required=True)
    ap.add_argument("--root", default=".")
    ap.add_argument("--workers", type=int, default=8)
    args = ap.parse_args()
    args.old, args.new = os.path.abspath(args.old), os.path.abspath(args.new)
    items = sources(args.root)
    with cf.ThreadPoolExecutor(args.workers) as ex:
        res = list(ex.map(lambda it: one(args, it), items))
    print(f"{len(items)} distinct programs; compile, old {sum(r['old'][0] == 0 for r in res)}, "
          f"new {sum(r['new'][0] == 0 for r in res)}")
    moved = [r for r in res if (r["old"][0] == 0) != (r["new"][0] == 0)]
    print("verdict changed:", len(moved))
    for r in moved:
        print("  ", r["sha"][:12], r["origin"], r["new"][2].split("\n")[0][:200])
    print("programs with FMT-001 as a warning, old:", sum(bool(r["a"]) for r in res), " new:", sum(bool(r["b"]) for r in res))
    diff = [r for r in res if r["a"] != r["b"]]
    print("programs whose FMT-001 warnings differ:", len(diff), " of them compile:", sum(r["ran"] is not None for r in diff))
    tally = collections.Counter()
    for r in diff:
        print("  ", r["sha"][:12], r["origin"], "exact" if r["exact"] else "")
        old_text = {(ln, t): h for ln, t, h in r["a"]}
        for ln, text, hint in r["b"]:
            if old_text.get((ln, text)) == hint:
                continue
            kind = "hint changed" if (ln, text) in old_text else "new warning"
            printed = "not run" if r["ran"] is None else "printed as written" if text in r["ran"][1] else "not printed"
            tally[(kind, printed)] += 1
            print(f"      line {ln}: {kind}, {printed}: `{text}` {hint}")
    for k, n in tally.most_common():
        print(n, *k)
    other = [r for r in res if r["a"] == r["b"] and r["old"][2] != r["new"][2]]
    print("another difference on stderr:", len(other))
    for r in other[:10]:
        lines = [(x, y) for x, y in zip(r["old"][2].split("\n"), r["new"][2].split("\n")) if x != y][:1]
        print("  ", r["sha"][:12], r["origin"], *[f"\n      - {x[:200]}\n      + {y[:200]}" for x, y in lines])
    return 0


if __name__ == "__main__":
    sys.exit(main())
