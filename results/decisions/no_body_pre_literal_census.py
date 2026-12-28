#!/usr/bin/env python3
"""Census of D152 (a function with no body is SYN-001) and of the CON-001 warning for a literal argument
that a @pre rejects (2026-12-28).

    python3 results/decisions/no_body_pre_literal_census.py --old OLD --new NEW [--workers 8] [--root .]
    python3 results/decisions/no_body_pre_literal_census.py --new NEW --contracts 1500

The first form compiles every distinct program of the D127 to D150 census (archived attempts, the replay set,
the examples, the training answers) with the binary before the change and the one after. It lists each program
whose verdict or diagnostics differ, and runs each program that has the new warning, to see whether the call
stops it with CON-001.

The second form writes random contracts and calls with literal arguments, compiles and runs each, and compares
the warning with what happened: a warning on a call that ran, or none on a call that CON-001 stopped, is a
disagreement.
"""
import argparse
import collections
import concurrent.futures as cf
import os
import random
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from campaign_d127_d150_census import TAG, run, sources  # noqa: E402

WARNING = "warning: [CON-001]"


def compile_both(args, item):
    sha, src, origin, exact = item
    with tempfile.TemporaryDirectory(prefix="c_") as d:
        with open(os.path.join(d, "p.aether"), "w", encoding="utf-8") as fh:
            fh.write(src)
        old = run([args.old, "--no-cache", "--no-run", "p.aether"], d)
        new = run([args.new, "--no-cache", "--no-run", "p.aether"], d)
        ran = run([args.new, "--no-cache", "p.aether"], d) if WARNING in new[2] and new[0] == 0 else None
    return {"sha": sha, "origin": origin, "exact": exact, "old": old, "new": new, "ran": ran}


def census(args) -> int:
    items = sources(args.root)
    print(f"{len(items)} distinct programs")
    with cf.ThreadPoolExecutor(args.workers) as ex:
        res = list(ex.map(lambda it: compile_both(args, it), items))
    print("compile, old:", sum(r["old"][0] == 0 for r in res), " new:", sum(r["new"][0] == 0 for r in res))
    refused = [r for r in res if r["old"][0] == 0 and r["new"][0] != 0]
    accepted = [r for r in res if r["old"][0] != 0 and r["new"][0] == 0]
    print("compiled before, refused now:", len(refused), " refused before, compiled now:", len(accepted))
    for r in refused + accepted:
        print("  ", r["sha"][:12], r["origin"], "exact" if r["exact"] else "", r["new"][2].split("\n")[0][:200])
    warned = [r for r in res if WARNING in r["new"][2]]
    print("programs with the new warning:", len(warned), " of them compile:", sum(r["ran"] is not None for r in warned))
    for r in warned:
        stop = "not run" if r["ran"] is None else "stops with CON-001" if "[CON-001]" in r["ran"][2].replace(
            WARNING, "") else f"exit {r['ran'][0]}"
        print("  ", r["sha"][:12], r["origin"], "exact" if r["exact"] else "", stop)
    other = collections.Counter()
    for r in res:
        if r["old"][0] != 0 and r["new"][0] != 0 and r["old"][2] != r["new"][2] and WARNING not in r["new"][2]:
            other[(" ".join(sorted(set(TAG.findall(r["old"][2])))), " ".join(sorted(set(TAG.findall(r["new"][2])))),
                   r["new"][2].split("\n")[0].split(": ", 1)[-1][:90])] += 1
    print("refused by both with another diagnostic:", sum(other.values()))
    for k, n in other.most_common(30):
        print("  ", n, k)
    return 0


INTS = ["0", "1", "-1", "7", "-4", "0x10", "9223372036854775807", "-9223372036854775807", "100"]
REALS = ["0.0", "1.5", "-2.25", "0.1", "1e3", "3"]
TEXTS = ['""', '"a"', '"ab"', '"A"']
BOOLS = ["true", "false"]


def contract(rng):
    params = []
    for i in range(rng.randint(1, 3)):
        params.append((f"p{i}", rng.choice(["Int", "Int", "Real", "Text", "Bool"])))
    pool = {"Int": INTS, "Real": REALS, "Text": TEXTS, "Bool": BOOLS}

    def atom():
        name, ty = rng.choice(params)
        same = [n for n, t in params if t == ty and n != name]
        other = rng.choice(same) if same and rng.random() < 0.4 else rng.choice(pool[ty])
        if ty in ("Text", "Bool"):
            return rng.choice([f"{name} {rng.choice(['==', '!='])} {other}"] + ([name, "!" + name] if ty == "Bool" else
                                                                             [f"length({name}) > 0"]))
        return f"{name} {rng.choice(['<', '<=', '>', '>=', '==', '!='])} {other}"

    def cond(depth):
        if depth == 0 or rng.random() < 0.4:
            return atom()
        c = f"{cond(depth - 1)} {rng.choice(['&&', '||'])} {cond(depth - 1)}"
        return rng.choice([c, f"({c})", f"!({c})"])

    pres = "".join(f"@pre {cond(2)}\n" for _ in range(rng.randint(1, 2)))
    head = ", ".join(f"{n}: {t}" for n, t in params)
    lits = ", ".join(rng.choice(pool[t]) for _, t in params)
    return f"{pres}fn f({head}) -> Int {{ ret 1; }}\nfn main() -> Void {{ fx {{ println(f({lits})); }} }}\n"


def contracts(args) -> int:
    rng = random.Random(20261228)
    progs = [contract(rng) for _ in range(args.contracts)]

    def one(src):
        with tempfile.TemporaryDirectory(prefix="c_") as d:
            with open(os.path.join(d, "p.aether"), "w", encoding="utf-8") as fh:
                fh.write(src)
            return src, run([args.new, "--no-cache", "p.aether"], d)

    tally = collections.Counter()
    with cf.ThreadPoolExecutor(args.workers) as ex:
        for src, (rc, out, err) in ex.map(one, progs):
            warned = WARNING in err
            stopped = "[CON-001]" in err.replace(WARNING, "")
            what = "stopped" if stopped else "ran" if rc == 0 and out == "1\n" else "refused"
            unknown = "length(" in src
            tally[(what, "warned" if warned else "silent", "has a call in the @pre" if unknown else "")] += 1
            if (warned and what == "ran") or (what == "stopped" and not warned and not unknown) or what == "refused":
                print("--- disagreement" if what != "refused" else "--- refused", rc, err.strip()[:300], "\n" + src)
    for k, n in sorted(tally.items()):
        print(n, *k)
    return 0


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--old")
    ap.add_argument("--new", required=True)
    ap.add_argument("--root", default=".")
    ap.add_argument("--workers", type=int, default=8)
    ap.add_argument("--contracts", type=int, default=0)
    args = ap.parse_args()
    args.new = os.path.abspath(args.new)
    if args.contracts:
        return contracts(args)
    if not args.old:
        ap.error("--old is needed for the census")
    args.old = os.path.abspath(args.old)
    return census(args)


if __name__ == "__main__":
    sys.exit(main())
