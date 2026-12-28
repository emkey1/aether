#!/usr/bin/env python3
"""Do models drop @pure so that they can print from a function? (2026-12-28, the `dbg` idea)

    python3 results/decisions/pure_dropped_census.py [ROOT]

It takes every pair of consecutive attempts at one task in bench/results and compares the functions that both
have: which were @pure in the first and are not in the second, and whether a print came with the change. Each
function that gained a print is shown, to be read: the program's own output is not a debug print.
"""
import collections
import concurrent.futures as cf
import glob
import gzip
import json
import re
import sys

FN = re.compile(r"((?:^[ \t]*@[^\n]*\n(?:[ \t]*(?://[^\n]*)?\n)*)*)^[ \t]*(?:export\s+)?fn\s+(\w+)\s*\(", re.M)
OUT = re.compile(r"\b(?:print|println|write|writeln)\s*\(")

def functions(src):
    got = {}
    for m in FN.finditer(src):
        i = src.find("{", m.end())
        if i < 0: continue
        depth, j = 0, i
        while j < len(src):
            c = src[j]
            if c == '"':
                j += 1
                while j < len(src) and src[j] != '"': j += 2 if src[j] == "\\" else 1
            elif c == "{": depth += 1
            elif c == "}":
                depth -= 1
                if depth == 0: break
            j += 1
        got[m.group(2)] = ("@pure" in m.group(1), src[i:j + 1])
    return got

def pairs(o, path):
    if isinstance(o, dict):
        for v in o.values(): yield from pairs(v, path)
    elif isinstance(o, list):
        srcs = [v for v in o if isinstance(v, dict) and isinstance(v.get("source_code"), str) and v["source_code"].strip()]
        if len(srcs) > 1:
            for a, b in zip(srcs, srcs[1:]): yield a, b
        for v in o: yield from pairs(v, path)

def one(f):
    n = collections.Counter(); found = []
    try:
        with (gzip.open(f, "rt", encoding="utf-8") if f.endswith(".gz") else open(f, encoding="utf-8")) as fh: d = json.load(fh)
    except Exception: return n, found
    seen = set()
    for a, b in pairs(d, f):
        key = (a["source_code"], b["source_code"])
        if key in seen: continue
        seen.add(key)
        n["pairs"] += 1
        fa, fb = functions(a["source_code"]), functions(b["source_code"])
        if any(p for p, _ in fa.values()): n["first of the pair uses @pure"] += 1
        text = json.dumps({k: v for k, v in a.items() if k != "source_code"})
        for name, (pure, body) in fa.items():
            if not pure or name not in fb: continue
            n["@pure functions kept by name"] += 1
            pure2, body2 = fb[name]
            if pure2:
                if OUT.search(body2) and not OUT.search(body): n["kept @pure, a print added"] += 1; found.append(("KEPT+PRINT", f, name, body, body2))
                continue
            n["@pure dropped"] += 1
            before, after = bool(OUT.search(body)), bool(OUT.search(body2))
            kind = "print before and after" if before and after else "print added" if after else "print removed too" if before else "no print either time"
            n["  dropped, " + kind + (" (ANN-001 shown)" if "ANN-001" in text else "")] += 1
            found.append((kind, f, name, body, body2))
    return n, found

if __name__ == "__main__":
    files = [f for f in glob.glob((sys.argv[1:] or ["."])[0] + "/bench/results/**/*.json*", recursive=True) if f.endswith((".json", ".json.gz"))]
    total = collections.Counter(); found = []
    with cf.ProcessPoolExecutor(6) as ex:
        for n, fs in ex.map(one, files, chunksize=8): total += n; found += fs
    print(len(files), "files"); [print(f"{v:7} {k}") for k, v in total.items()]
    for kind, f, name, a, b in [x for x in found if x[0] in ("print added", "KEPT+PRINT")][:14]:
        print("=====", kind, f.split("bench/results/")[1], name); print(a[:700]); print("  ----->"); print(b[:900])
