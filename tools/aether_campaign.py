#!/usr/bin/env python3
"""Bug-hunting campaign runner: Aether programs that carry their own oracles.

Aether has no second implementation to diff against, so each program here
says how to know its right answer, in a
header of `// campaign:` comment lines at the top of the file:

  // campaign: area=ints oracle=twin,self
  // campaign: expect=ok                 ok (default) | reject=CODE[|CODE] | trap=TAG | rc=N
  // campaign: warn=NARROW-001           warnings the program may print (stderr)
  // campaign: meta=all                  metamorphic variants to run: all, none, or a
  //                                     list such as rename,synonyms,-reorder
  // campaign: unordered                 compare stdout as a multiset of lines (par)
  // campaign: doc=full:332              the guide, manual or spec line it pins

Oracles, by sidecar and by kind:

  twin     NAME.py, a Python program whose stdout is the expected stdout
           (NAME.in is stdin for both; NAME.args the arguments of both;
           NAME.flags compiler flags such as `--deny io` for every run)
  out      NAME.out, the expected stdout, derived by hand from the docs
  self     the program checks itself: any stdout line containing `FAIL` fails it
  reject   expect=reject=CODE: --no-run must fail and print CODE
  trap     expect=trap=TAG: the run must stop with TAG (an AETH-RUNTIME tag or a code)

Every program also gets the oracles that need no expected output:

  crash    a signal, an abort, a sanitizer report or "internal error" text
  hang     no exit within --timeout seconds
  uncoded  a failing compile whose --diagnostics-json has a record with code null,
           or an error line in stderr with no [CODE] and no AETH-RUNTIME tag
  long     stderr over 1,200 characters on a failing program
  O0       -O0 must print what the default build prints (stdout and exit status)
  cache    a second run from cached bytecode must print what the first printed
  meta     each metamorphic variant must print what the program prints

Usage:
  python3 tools/aether_campaign.py [--aether BIN] [--dir D] [NAME ...] [--json OUT]
                                   [--no-meta] [--no-diff] [--keep DIR] [-j N] [-v]
Exit status: 0 nothing new found, 1 a finding not in known.tsv, 2 setup error.
"""
import argparse
import concurrent.futures
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
DEFAULT_DIR = os.path.join(REPO, "tests", "campaign", "progs")
KNOWN = os.path.join(REPO, "tests", "campaign", "known.tsv")
sys.path.insert(0, HERE)
import aether_campaign_meta as meta  # noqa: E402

TAG = re.compile(r"\[([A-Z]{2,10}-\d{3})\]")
RUNTIME_TAG = re.compile(r"\b(AETH-RUNTIME-[A-Z0-9-]+)\b")
CRASH_TEXT = re.compile(
    r"Segmentation fault|Bus error|Assertion failed|AddressSanitizer|"
    r"UndefinedBehaviorSanitizer|runtime error:|Abort trap|internal error|"
    r"double free|heap-use-after-free|stack smashing", re.I)
# stderr lines that are not errors themselves: hints, help pointers, locations.
BENIGN = re.compile(r"^\s*(hint:|help:|note:|\[Error Location\]|warning|\^|>|\||[0-9]+ \||$)", re.I)
ERRORISH = re.compile(r"error|not found|expects|fatal|undefined|unexpected|failed|invalid|cannot", re.I)
LONG_STDERR = 1200


def parse_header(src):
    """The `// campaign:` lines as a dict of key -> value (flags map to True)."""
    h = {"expect": "ok", "meta": "all", "oracle": "", "warn": ""}
    lines = src.splitlines()
    # A leading byte-order mark and a `#!` line come before the header (g5c_019).
    # The metamorphic rewrites work line by line and would move them, so such a
    # program has no metamorphic lap.
    if lines and lines[0].startswith("\ufeff"):
        lines[0] = lines[0][1:]
        h["meta"] = "none"
    if lines and lines[0].startswith("#!"):
        lines = lines[1:]
        h["meta"] = "none"
    for line in lines:
        s = line.strip()
        if not s:
            continue
        if not s.startswith("//"):
            break
        m = re.match(r"//\s*campaign:\s*(.*)$", s)
        if not m:
            continue
        for item in m.group(1).split():
            if "=" in item:
                k, v = item.split("=", 1)
                h[k] = v
            else:
                h[item] = True
    return h


def run(cmd, cwd, timeout, env=None, stdin_text=""):
    t0 = time.time()
    try:
        p = subprocess.run(cmd, cwd=cwd, input=stdin_text.encode(), capture_output=True,
                           timeout=timeout, env=env)
        return {"rc": p.returncode, "out": p.stdout.decode("utf-8", "replace"),
                "err": p.stderr.decode("utf-8", "replace"), "secs": time.time() - t0,
                "hang": False}
    except subprocess.TimeoutExpired as e:
        return {"rc": None, "out": (e.stdout or b"").decode("utf-8", "replace"),
                "err": (e.stderr or b"").decode("utf-8", "replace"),
                "secs": time.time() - t0, "hang": True}


def codes_of(text):
    return set(TAG.findall(text)) | set(RUNTIME_TAG.findall(text))


def uncoded_lines(err):
    """Error-looking stderr lines that carry no code and continue no coded line."""
    bad = []
    coded_block = False
    for line in err.splitlines():
        if TAG.search(line) or RUNTIME_TAG.search(line):
            coded_block = True
            continue
        if BENIGN.match(line):
            continue
        # A line that starts at column 0 with a file:line: prefix opens a new message.
        if re.match(r"^\S+:\d+:", line) or re.match(r"^(Error|Runtime|Compile|Fatal)", line):
            coded_block = False
        if coded_block:
            continue
        # A message that names its source line and carries no code is uncoded
        # whatever its words ("read_lines: 'x' has too many lines." passed).
        if ERRORISH.search(line) or re.match(r"^\S+\.aether:\d+: ", line):
            bad.append(line.strip())
    return bad


class Prog:
    def __init__(self, path):
        self.path = path
        self.name = os.path.splitext(os.path.basename(path))[0]
        with open(path, encoding="utf-8") as f:
            self.src = f.read()
        self.h = parse_header(self.src)
        base = os.path.splitext(path)[0]
        self.twin = base + ".py" if os.path.exists(base + ".py") else None
        self.outfile = base + ".out" if os.path.exists(base + ".out") else None
        self.infile = base + ".in" if os.path.exists(base + ".in") else None
        self.files = base + ".files" if os.path.exists(base + ".files") else None
        self.stdin = open(self.infile, encoding="utf-8", newline="").read() if self.infile else ""
        # NAME.flags: compiler flags for every run (`--deny io`); NAME.args: the program's arguments
        self.flags = open(base + ".flags", encoding="utf-8").read().split() if os.path.exists(base + ".flags") else []
        self.args = open(base + ".args", encoding="utf-8").read().split() if os.path.exists(base + ".args") else []


def stage(prog, workdir, src=None):
    """Copy the program (or a variant's source) and its .files into workdir."""
    os.makedirs(workdir, exist_ok=True)
    target = os.path.join(workdir, os.path.basename(prog.path))
    with open(target, "w", encoding="utf-8") as f:
        f.write(prog.src if src is None else src)
    if prog.files:
        for line in open(prog.files, encoding="utf-8"):
            parts = line.split()
            if not parts:
                continue
            s = os.path.join(os.path.dirname(prog.path), parts[0])
            d = parts[1] if len(parts) > 1 else os.path.basename(s)
            shutil.copy(s, os.path.join(workdir, d))
    return target


def compare_out(got, want, unordered):
    if unordered:
        return sorted(got.splitlines()) == sorted(want.splitlines())
    return got == want


def short(s, n=300):
    s = s.replace("\n", "\\n")
    return s if len(s) <= n else s[:n] + "..."


def diff_text(got, want):
    g, w = got.splitlines(), want.splitlines()
    for i in range(max(len(g), len(w))):
        a = g[i] if i < len(g) else "<missing>"
        b = w[i] if i < len(w) else "<missing>"
        if a != b:
            return "line %d: got %r want %r" % (i + 1, a[:160], b[:160])
    if got != want:
        return "trailing newline/bytes differ"
    return "same lines"


def hygiene(r, add, failing, want_rc=None):
    if r["hang"]:
        add("hang", "no exit in time")
        return
    rc = r["rc"]
    # A status of 128 or more is a crash, unless the program asks for that
    # status with `expect=rc=N` (`exit(200)` is valid).
    if rc is not None and (rc < 0 or rc >= 128) and rc != want_rc:
        add("crash", "exit %s: %s" % (rc, short(r["err"], 300)))
    elif CRASH_TEXT.search(r["err"]):
        add("crash", short(r["err"], 300))
    if failing:
        bad = uncoded_lines(r["err"])
        if bad:
            add("uncoded", " / ".join(bad)[:300])
        if len(r["err"]) > LONG_STDERR:
            add("long-stderr", "%d chars" % len(r["err"]))


def json_hygiene(rj, add):
    if rj["hang"] or rj["rc"] == 0:
        return
    # --diagnostics-json writes the array to stderr (the campaign read stdout
    # until 2026-12-16, so this check never fired)
    text = rj["out"] if rj["out"].lstrip().startswith("[") else rj["err"]
    if text.startswith("["):
        start = 0
    else:
        start = text.find("\n[")
        start = start + 1 if start >= 0 else -1
    end = text.rfind("]")
    try:
        recs = json.loads(text[start:end + 1]) if start >= 0 and end > start else []
    except ValueError:
        add("json-broken", short(text, 200))
        return
    for rec in recs if isinstance(recs, list) else []:
        if rec.get("code") is None:
            add("uncoded-json", short(rec.get("message", ""), 200))


def check_program(prog, args):
    findings = []
    tmp = tempfile.mkdtemp(prefix="camp_" + prog.name + "_")
    env = dict(os.environ)
    env["HOME"] = os.path.join(tmp, "home")  # a private bytecode cache
    os.makedirs(env["HOME"], exist_ok=True)

    def add(kind, detail):
        findings.append({"kind": kind, "detail": detail})

    try:
        expect = str(prog.h.get("expect", "ok"))
        unordered = bool(prog.h.get("unordered"))
        allowed_warn = set(filter(None, str(prog.h.get("warn", "")).split(",")))
        base_dir = os.path.join(tmp, "base")
        target = stage(prog, base_dir)
        fname = os.path.basename(target)
        aether = [args.aether] + prog.flags

        # --- invalid programs: compile only --------------------------------
        if expect.startswith("reject="):
            want = set(expect.split("=", 1)[1].split("|"))
            r = run(aether + ["--no-cache", "--no-run", fname], base_dir, args.timeout, env)
            hygiene(r, add, failing=True)
            if r["hang"]:
                return findings, r
            if r["rc"] == 0:
                add("accepts-invalid", "compiled; wanted " + "|".join(sorted(want)))
            else:
                rj = run(aether + ["--no-cache", "--no-run", "--diagnostics-json", fname],
                         base_dir, args.timeout, env)
                json_hygiene(rj, add)
                got = codes_of(r["err"])
                if not (got & want):
                    add("wrong-code", "wanted %s, got %s: %s" % (
                        "|".join(sorted(want)), ",".join(sorted(got)) or "none",
                        short(r["err"], 240)))
            return findings, r

        # --- programs that run -----------------------------------------------
        r = run(aether + ["--no-cache", fname] + prog.args, base_dir, args.timeout, env, prog.stdin)
        failing = r["rc"] != 0
        hygiene(r, add, failing=failing,
                want_rc=int(expect.split("=", 1)[1]) if expect.startswith("rc=") else None)
        if r["hang"]:
            return findings, r
        if failing:
            rj = run(aether + ["--no-cache", "--no-run", "--diagnostics-json", fname],
                     base_dir, args.timeout, env)
            json_hygiene(rj, add)
            if expect == "ok":
                add("rejects-valid" if rj["rc"] != 0 else "run-fails", short(r["err"], 400))
        if expect.startswith("trap="):
            tag = expect.split("=", 1)[1]
            if r["rc"] == 0:
                add("trap-missing", "ran to the end; wanted " + tag)
            elif rj["rc"] != 0:
                # A compile error is not a run-time stop, even when its hint
                # names the tag (g5a_008 passed that way).
                add("trap-wrong", "did not compile; wanted a run-time stop with %s: %s" % (
                    tag, short(r["err"], 300)))
            elif "[" + tag + "]" not in r["err"]:
                add("trap-wrong", "wanted %s: %s" % (tag, short(r["err"], 300)))
        if expect.startswith("rc="):
            want_rc = int(expect.split("=", 1)[1])
            if r["rc"] != want_rc:
                add("wrong-rc", "wanted rc %d, got %s: %s" % (want_rc, r["rc"], short(r["err"], 200)))
        if not failing or expect.startswith("rc="):
            stray = codes_of(r["err"]) - allowed_warn
            if stray:
                add("unexpected-diag", "%s: %s" % (",".join(sorted(stray)), short(r["err"], 300)))
            missing = allowed_warn - codes_of(r["err"]) if prog.h.get("warn_required") else set()
            if missing:
                add("warn-missing", ",".join(sorted(missing)))

        # --- expected stdout ---------------------------------------------------
        want = None
        if prog.twin:
            t = run([sys.executable, "-I", prog.twin] + prog.args, os.path.dirname(prog.twin), args.timeout,
                    stdin_text=prog.stdin)
            if t["rc"] != 0:
                add("twin-broken", short(t["err"], 300))
            else:
                want = t["out"]
        elif prog.outfile:
            want = open(prog.outfile, encoding="utf-8").read()
        if want is not None and not compare_out(r["out"], want, unordered):
            add("wrong-output", diff_text(r["out"], want))
        for line in r["out"].splitlines():
            if "FAIL" in line:
                add("self-check", line.strip()[:300])
                break

        # --- differential runs -------------------------------------------------
        # Each run starts from the staged files: a program's own writes
        # (`append_file`) must not leak into the next run.
        if not args.no_diff:
            shutil.rmtree(base_dir, ignore_errors=True)
            stage(prog, base_dir)
            r0 = run(aether + ["-O0", fname] + prog.args, base_dir, args.timeout, env, prog.stdin)
            if r0["hang"] or r0["rc"] != r["rc"] or not compare_out(r0["out"], r["out"], unordered):
                add("diff-O0", "rc %s vs %s; %s" % (r0["rc"], r["rc"], diff_text(r0["out"], r["out"])))
            shutil.rmtree(base_dir, ignore_errors=True)
            stage(prog, base_dir)
            c1 = run(aether + [fname] + prog.args, base_dir, args.timeout, env, prog.stdin)
            shutil.rmtree(base_dir, ignore_errors=True)
            stage(prog, base_dir)
            c2 = run(aether + [fname] + prog.args, base_dir, args.timeout, env, prog.stdin)
            for label, c in (("cache-write", c1), ("cache-read", c2)):
                if c["hang"] or c["rc"] != r["rc"] or not compare_out(c["out"], r["out"], unordered):
                    add("diff-" + label, "rc %s vs %s; %s" % (
                        c["rc"], r["rc"], diff_text(c["out"], r["out"])))

        # --- metamorphic variants ----------------------------------------------
        if not args.no_meta and (not failing or expect != "ok"):
            for vname, vsrc in meta.variants(prog.src, prog.h.get("meta", "all")):
                if vsrc == prog.src:
                    continue
                vdir = os.path.join(tmp, "meta_" + vname)
                stage(prog, vdir, vsrc)
                rv = run(aether + ["--no-cache", fname] + prog.args, vdir, args.timeout, env, prog.stdin)
                same_out = compare_out(rv["out"], r["out"], unordered or vname == "par")
                if rv["hang"]:
                    add("meta-" + vname, "hang")
                elif rv["rc"] != r["rc"] or not same_out:
                    add("meta-" + vname, "rc %s vs %s; %s | %s" % (
                        rv["rc"], r["rc"], diff_text(rv["out"], r["out"]), short(rv["err"], 300)))
                    if args.keep:
                        os.makedirs(args.keep, exist_ok=True)
                        with open(os.path.join(args.keep, prog.name + "." + vname + ".aether"),
                                  "w", encoding="utf-8") as f:
                            f.write(vsrc)
        return findings, r
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


def load_known():
    """known.tsv rows: program, kind, finding id (a triaged finding, not a new one)."""
    known = {}
    if os.path.exists(KNOWN):
        for line in open(KNOWN, encoding="utf-8"):
            if line.startswith("#") or not line.strip():
                continue
            parts = line.rstrip("\n").split("\t")
            if len(parts) >= 3:
                known[(parts[0], parts[1])] = parts[2]
    return known


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--aether", default=os.environ.get("AETHER_BIN", os.path.join(REPO, "build", "aether")))
    ap.add_argument("--dir", default=DEFAULT_DIR)
    ap.add_argument("names", nargs="*", help="substrings of program names")
    ap.add_argument("--json", help="write every result here")
    ap.add_argument("--no-meta", action="store_true")
    ap.add_argument("--no-diff", action="store_true")
    ap.add_argument("--timeout", type=float, default=20.0)
    ap.add_argument("--keep", help="keep failing metamorphic variants in this directory")
    ap.add_argument("-j", type=int, default=2)
    ap.add_argument("-v", action="store_true")
    args = ap.parse_args()
    args.aether = os.path.abspath(args.aether)
    if not os.access(args.aether, os.X_OK):
        print("no aether binary at " + args.aether, file=sys.stderr)
        return 2
    paths = sorted(os.path.join(args.dir, f) for f in os.listdir(args.dir) if f.endswith(".aether"))
    if args.names:
        paths = [p for p in paths if any(n in os.path.basename(p) for n in args.names)]
    progs = [Prog(p) for p in paths]
    known = load_known()
    results = {}
    with concurrent.futures.ThreadPoolExecutor(max_workers=args.j) as ex:
        futs = {ex.submit(check_program, p, args): p for p in progs}
        for fut in concurrent.futures.as_completed(futs):
            p = futs[fut]
            try:
                fnd, r = fut.result()
            except Exception as e:  # a harness bug must not hide the other programs
                fnd, r = [{"kind": "harness-error", "detail": repr(e)}], {"secs": 0}
            results[p.name] = {"area": p.h.get("area", ""), "findings": fnd,
                               "secs": round(r.get("secs", 0), 2)}
    new = 0
    for name in sorted(results):
        res = results[name]
        for f in res["findings"]:
            f["known"] = known.get((name, f["kind"]), "")
            if not f["known"]:
                new += 1
        if res["findings"] or args.v:
            tags = ", ".join(f["kind"] + ("=" + f["known"] if f["known"] else "")
                             for f in res["findings"]) or "ok"
            print("%-36s %s" % (name, tags))
            if args.v:
                for f in res["findings"]:
                    print("    %s: %s" % (f["kind"], f["detail"]))
    clean = sum(1 for r in results.values() if not r["findings"])
    print("\n%d programs, %d clean, %d findings not in known.tsv" % (len(results), clean, new))
    if args.json:
        with open(args.json, "w", encoding="utf-8") as f:
            json.dump(results, f, indent=1, sort_keys=True)
    return 1 if new else 0


if __name__ == "__main__":
    sys.exit(main())
