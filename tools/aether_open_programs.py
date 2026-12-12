#!/usr/bin/env python3
"""I9: open-ended programs. What does a model write when it chooses the program?

The roadmap's I9 (docs/aether_roadmap.md; decisions D98 and D125). Every board
hands the model a task; this asks it to choose one. A dated category file
(bench/open_programs/categories-YYYYMMDD.json) fixes everything before a run:
the categories, the features each must use, the number of programs, the seeds,
the oracle models and the comparison rules.

Three steps, which may run on different machines (the model under test's
server, the queue that serves the oracle models):

  generate  per category and program, two calls to the model under test, so the
            claim cannot follow the code: a specification (one concrete input,
            its exact expected stdout), then the program in a fresh call, with
            the benchmark's own first-attempt prompt. Each program is compiled
            (--no-run) and run with the grader. Resumable.
  oracle    per specification, a Python implementation by each oracle model
            (models not under test), shown the specification without its
            expected stdout, run in the harness's Python sandbox. Resumable.
  report    the ladder (parsed, compiles, runs cleanly, prints its
            specification's output, matches the oracle), the silent-wrong
            share, required features used, contract stops, the failing
            programs' diagnostics, invented names, and a near-duplicate check
            against the training corpus. Reported, not deciding.

The programs are model outputs and do not become training data without the
owner's decision (D98).
"""

from __future__ import annotations

import argparse
import dataclasses
import json
import pathlib
import re
import sys
import tempfile
import textwrap
import time
from collections import Counter, defaultdict
from typing import Any

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import aether_doc_bench as adb  # noqa: E402

REPO_ROOT = adb.REPO_ROOT
SCHEMA = "aether-open-programs/1"


# --------------------------------------------------------------------------- files

def load_categories(path: pathlib.Path) -> dict[str, Any]:
    doc = json.loads(path.read_text(encoding="utf-8"))
    for key in ("version", "programs_per_category", "spec_call", "features", "categories", "oracle"):
        if key not in doc:
            raise SystemExit(f"{path}: missing {key!r}")
    for cat in doc["categories"]:
        for feat in cat["requires"]:
            if feat not in doc["features"]:
                raise SystemExit(f"{path}: category {cat['id']} requires unknown feature {feat!r}")
    doc["_sha256"] = adb.sha256_file(path)
    doc["_path"] = adb.display_path(path)
    return doc


def load_json(path: pathlib.Path, default: Any) -> Any:
    if path.exists():
        return json.loads(path.read_text(encoding="utf-8"))
    return default


def save_json(path: pathlib.Path, payload: Any) -> None:
    adb.write_json_atomic(path, payload)


def load_destinations(path: pathlib.Path) -> list[adb.Destination]:
    """The harness's loader, plus ${VAR} references in preferred_targets resolved
    from the environment or the private fleet overlay: a queue's target names
    are fleet facts and stay out of the tracked destination files."""
    dests = adb.load_destinations(path)
    for d in dests:
        if d.preferred_targets:
            d.preferred_targets = [adb._expand_fleet_refs(t) for t in d.preferred_targets]
            missing = [t for t in d.preferred_targets if "${" in t]
            if missing:
                raise SystemExit(f"{path}: destination {d.destination_id} names an unset target {missing}")
    return dests


# --------------------------------------------------------------------------- text helpers

def normalize_output(text: str) -> str:
    """The comparison the category file names: CRLF to LF, trailing spaces on
    each line removed, trailing blank lines removed."""
    lines = (text or "").replace("\r\n", "\n").replace("\r", "\n").split("\n")
    lines = [line.rstrip() for line in lines]
    while lines and lines[-1] == "":
        lines.pop()
    return "\n".join(lines)


def outputs_match(expected: str, observed: str) -> bool:
    return normalize_output(expected) == normalize_output(observed)


def strip_comments(source: str) -> str:
    """Aether source with // comments and string literals' contents removed, so
    a feature named only in a comment or a string does not count."""
    out = []
    for line in source.splitlines():
        line = re.sub(r'"(?:[^"\\]|\\.)*"', '""', line)
        cut = line.find("//")
        out.append(line if cut == -1 else line[:cut])
    return "\n".join(out)


def method_in_type(code: str) -> bool:
    for match in re.finditer(r"(?m)^\s*type\s+[A-Z]\w*\s*\{", code):
        depth, i = 1, match.end()
        start = i
        while i < len(code) and depth:
            if code[i] == "{":
                depth += 1
            elif code[i] == "}":
                depth -= 1
            i += 1
        if re.search(r"\bfn\s+[A-Za-z_]\w*\s*\(", code[start:i]):
            return True
    return False


def features_used(source: str, features: dict[str, Any]) -> dict[str, bool]:
    code = strip_comments(source)
    used: dict[str, bool] = {}
    for name, spec in features.items():
        if spec.get("check") == "method_in_type":
            used[name] = method_in_type(code)
        else:
            used[name] = re.search(spec["pattern"], code) is not None
    return used


# --------------------------------------------------------------------------- prompts

def spec_prompt(doc_name: str, doc_text: str, cat: dict[str, Any], features: dict[str, Any],
                earlier_titles: list[str]) -> str:
    required = "\n".join(f"- {features[f]['label']}" for f in cat["requires"])
    earlier = "\n".join(f"- {t}" for t in earlier_titles) if earlier_titles else "- (none yet)"
    lo, hi = cat["lines"]
    # Dedent the template first and fill it in after: a multi-line value inside
    # an f-string would defeat dedent and indent the whole prompt.
    return textwrap.dedent(
        """\
        You are designing an original program in Aether, a small statically typed language.

        {guide}

        Category: {name}
        {about}

        The program must use:
        {required}
        Its size: about {lo} to {hi} lines of Aether.

        Programs you have already designed in this category (choose something different):
        {earlier}

        Write a specification that another programmer could implement in Aether from the text alone:
        - say exactly what the program does and prints, so that its output is fully determined;
        - put every input value in the specification itself: the program reads no standard input and no arguments;
        - give the exact standard output the program prints for that data.

        Reply in exactly this format and nothing else:
        TITLE: <one line>
        SPECIFICATION:
        <the specification>
        EXPECTED STDOUT:
        ```text
        <the exact output>
        ```
        """
    ).format(guide=adb.build_guide_block(doc_name, doc_text), name=cat["name"], about=cat["about"],
             required=required, lo=lo, hi=hi, earlier=earlier)


def oracle_prompt(spec: dict[str, Any]) -> str:
    return textwrap.dedent(
        """\
        Write one complete Python 3 program, standard library only, that does exactly what the
        specification below describes. The program reads no standard input and no arguments; any files
        it uses, it creates itself in the working directory.

        The specification's author also wrote down the output they claim the program prints. Use it
        for the layout only: line order, labels, spacing, number formats. The values in it may be
        wrong. Compute every value from the specification; never print a line of the claimed output
        as a fixed string. If the specification and the claimed output disagree, follow the
        specification.

        Return only the program, in one ```python block.

        Title: {title}
        Specification:
        {body}

        Claimed output:
        ```text
        {claimed}```
        """
    ).format(title=spec["title"], body=spec["specification"], claimed=spec["expected_stdout"])


def copied_lines(source: str, expected_stdout: str) -> tuple[int, int]:
    """(lines of the claimed output that carry a digit and appear word for word in the source, such lines in all).
    An oracle program that holds most of them as fixed strings printed the claim instead of computing it."""
    lines = [ln.strip() for ln in expected_stdout.splitlines() if any(c.isdigit() for c in ln) and len(ln.strip()) >= 4]
    return sum(1 for ln in lines if ln in source), len(lines)


# --------------------------------------------------------------------------- parsing replies

# Headings may carry Markdown emphasis or heading marks (`**TITLE:**`, `## SPECIFICATION:`): formatting, not content.
_DECOR = r"[\s*_#]*"
_TITLE_RE = re.compile(rf"(?mi)^{_DECOR}TITLE[\s*_]*:[\s*_]*(.+?)\s*$")
_SPEC_RE = re.compile(rf"(?mi)^{_DECOR}SPECIFICATION[\s*_]*:[\s*_]*$")
_EXPECTED_RE = re.compile(rf"(?mi)^{_DECOR}EXPECTED\s+STDOUT[\s*_]*:[\s*_]*$")
_FENCE_RE = re.compile(r"```[^\n]*\n(.*?)\n?```", re.DOTALL)


def parse_spec_reply(raw: str) -> tuple[dict[str, Any] | None, str]:
    """(spec, "") or (None, reason)."""
    text = adb.strip_reasoning_block(adb.decode_bytelevel_artifacts(raw or "")).strip()
    title = _TITLE_RE.search(text)
    spec = _SPEC_RE.search(text)
    expected = _EXPECTED_RE.search(text)
    if not (title and spec and expected) or not (title.start() < spec.start() < expected.start()):
        return None, "missing TITLE, SPECIFICATION or EXPECTED STDOUT in that order"
    body = text[spec.end():expected.start()].strip()
    tail = text[expected.end():]
    fence = _FENCE_RE.search(tail)
    out = fence.group(1) if fence else tail.strip()
    if not body:
        return None, "empty specification"
    if not normalize_output(out):
        return None, "empty expected stdout"
    return {"title": title.group(1).strip().strip("*_").strip(), "specification": body,
            "expected_stdout": normalize_output(out) + "\n"}, ""


def python_from_reply(raw: str) -> str:
    return adb.sanitize_code(raw or "", "python")


# --------------------------------------------------------------------------- model calls

def call_model(prompt: str, destination: adb.Destination, temperature: float, seed: int | None,
               max_tokens: int | None) -> dict[str, Any]:
    """One call with this temperature and seed. Returns {"text", "usage", "error", "elapsed"}."""
    dest = dataclasses.replace(destination, temperature=temperature)
    options = adb.RequestOptions(seed=seed, max_tokens=max_tokens)
    start = time.time()
    try:
        payload = adb.run_model_with_deadline(prompt, dest, options)
    except Exception as exc:  # recorded, never fatal: the item is retried on resume
        return {"text": None, "usage": None, "error": f"{type(exc).__name__}: {exc}"[:2000],
                "elapsed": round(time.time() - start, 2)}
    text = (payload.get("raw_text") or payload.get("text")) if isinstance(payload, dict) else str(payload)
    return {"text": text, "usage": payload.get("usage") if isinstance(payload, dict) else None, "error": None,
            "elapsed": round(time.time() - start, 2), "finish_reason": payload.get("finish_reason") if isinstance(payload, dict) else None}


# --------------------------------------------------------------------------- grading one program

def grade_program(item_id: str, source: str, expected_stdout: str, args: argparse.Namespace) -> dict[str, Any]:
    task = adb.Task(task_id=item_id, title=item_id, prompt="", expected_stdout=expected_stdout,
                    timeout_seconds=args.timeout_seconds)
    with tempfile.TemporaryDirectory(prefix="aether-doc-bench-") as tmp:
        path = pathlib.Path(tmp) / f"{item_id}.aether"
        path.write_text(source, encoding="utf-8")
        flags = adb.aether_flags(args, task)
        comp = adb.run_captured([str(args.aether_bin), *flags, "--no-cache", "--no-run", str(path)],
                                cwd=pathlib.Path(tmp), timeout=args.timeout_seconds)
        compiled = comp["returncode"] == 0 and not comp["timed_out"]
        compile_diag = None
        if not compiled and not comp["timed_out"]:
            dj = adb.run_captured([str(args.aether_bin), *flags, "--no-cache", "--no-run", "--diagnostics-json", str(path)],
                                  cwd=pathlib.Path(tmp), timeout=args.timeout_seconds)
            try:
                compile_diag = adb._strip_run_dirs_in_diagnostics(json.loads((dj["stderr"] or "").strip()))
            except (json.JSONDecodeError, ValueError):
                compile_diag = None
    run = adb.compile_and_run(task, source, args) if compiled else None
    record = {
        "compiled": compiled,
        "compile_stderr": adb.strip_run_dirs(comp["stderr"])[:4000] if not compiled else "",
        "compile_diagnostics": compile_diag,
        "compile_timed_out": bool(comp["timed_out"]),
    }
    if run is not None:
        record["run"] = {k: run.get(k) for k in ("returncode", "stdout", "stderr", "diagnostics", "timed_out",
                                                "elapsed_seconds", "exact_stdout_match")}
        record["runs_cleanly"] = run["returncode"] == 0 and not run["timed_out"]
        record["prints_spec"] = record["runs_cleanly"] and outputs_match(expected_stdout, run["stdout"])
        record["prints_spec_exact"] = bool(run.get("exact_stdout_match"))
    else:
        record["runs_cleanly"] = False
        record["prints_spec"] = False
        record["prints_spec_exact"] = False
    return record


# --------------------------------------------------------------------------- generate

def item_key(cat_id: str, index: int) -> str:
    return f"{cat_id}-{index:02d}"


def cmd_generate(args: argparse.Namespace) -> int:
    cats = load_categories(args.categories)
    dests = load_destinations(args.destinations_config)
    if len(dests) != 1:
        raise SystemExit("generate takes a destinations file with exactly one destination (the model under test)")
    dest = dests[0]
    doc_name = args.docs
    if doc_name == "none":
        doc_text = ""
    else:
        doc_path = adb.DOC_VARIANTS.get(doc_name) if hasattr(adb, "DOC_VARIANTS") else None
        if args.doc_path:
            doc_path = args.doc_path
        if doc_path is None:
            raise SystemExit(f"unknown guide {doc_name!r}")
        doc_text = adb.read_text(pathlib.Path(doc_path))
    args.aether_bin = pathlib.Path(args.aether_bin).resolve()
    args.binary_sha256 = adb.sha256_file(args.aether_bin)
    if args.aether_bin_sha256 and args.aether_bin_sha256 != args.binary_sha256:
        raise SystemExit(f"--aether-bin sha256 is {args.binary_sha256}, not {args.aether_bin_sha256}")
    version = adb.run_captured([str(args.aether_bin), "--version"], cwd=REPO_ROOT, timeout=30)["stdout"].strip().splitlines()[:1]

    out = load_json(args.out, None)
    header = {
        "schema": SCHEMA, "step": "generate", "categories_version": cats["version"], "categories_sha256": cats["_sha256"],
        "destination": dest.destination_id, "model": dest.model, "docs": doc_name,
        "doc_sha256": adb.sha256_text(doc_text) if doc_text else None,
        "aether_version": version[0] if version else None, "aether_sha256": args.binary_sha256,
        "sandbox_deny": args.sandbox_deny,
    }
    if out is None:
        out = {**header, "started": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()), "items": {}}
    else:
        for key in ("categories_sha256", "destination", "model", "docs", "doc_sha256", "aether_sha256"):
            if out.get(key) != header[key]:
                raise SystemExit(f"resume: {key} differs ({out.get(key)!r} in {args.out}, {header[key]!r} now)")
    items = out["items"]
    n = args.limit_per_category or cats["programs_per_category"]
    sc = cats["spec_call"]
    only = set(args.only.split(",")) if args.only else None
    for ci, cat in enumerate(cats["categories"]):
        if only and cat["id"] not in only:
            continue
        for i in range(n):
            key = item_key(cat["id"], i)
            item = items.get(key)
            if item and item.get("done"):
                continue
            earlier = [items[item_key(cat["id"], j)]["spec"]["title"] for j in range(i)
                       if items.get(item_key(cat["id"], j), {}).get("spec")]
            seed = int(sc["seed_base"]) + 1000 * ci + i
            sp = spec_prompt(doc_name, doc_text, cat, cats["features"], earlier)
            reply = call_model(sp, dest, float(sc["temperature"]), seed, args.max_tokens)
            item = {"category": cat["id"], "index": i, "spec_seed": seed, "spec_prompt_sha256": adb.sha256_text(sp),
                    "spec_reply": reply, "done": False}
            if reply["error"]:
                items[key] = item
                save_json(args.out, out)
                print(f"{key}: specification call failed: {reply['error'][:160]}", flush=True)
                continue
            spec, why = parse_spec_reply(reply["text"])
            item["spec"] = spec
            item["spec_parse_error"] = why or None
            if spec is not None:
                item["spec_sha256"] = adb.sha256_text(json.dumps(spec, sort_keys=True))
                task = adb.Task(task_id=f"open_{key}", title=spec["title"], prompt=spec["specification"],
                                expected_stdout=spec["expected_stdout"])
                pp = adb.build_prompt(doc_name, doc_text, task)
                pc = cats.get("program_call", {})
                preply = call_model(pp, dest, float(pc.get("temperature", 0.0)), pc.get("seed", 42), args.max_tokens)
                item["program_reply"] = preply
                if preply["error"]:
                    items[key] = item
                    save_json(args.out, out)
                    print(f"{key}: program call failed: {preply['error'][:160]}", flush=True)
                    continue
                source = adb.sanitize_code(preply["text"] or "", "aether")
                item["source_code"] = source
                if source.strip():
                    item["grade"] = grade_program(f"open_{key}".replace("-", "_"), source, spec["expected_stdout"], args)
                else:  # e.g. the budget went on hidden reasoning: no program, which counts as not compiling
                    item["grade"] = {"compiled": False, "no_program": True, "runs_cleanly": False, "prints_spec": False,
                                     "prints_spec_exact": False, "compile_stderr": "", "compile_diagnostics": None}
            item["done"] = True
            items[key] = item
            save_json(args.out, out)
            g = item.get("grade") or {}
            print(f"{key}: {'spec ok' if spec else 'spec unparsed (' + why + ')'}"
                  + (f"; compiles={g.get('compiled')} clean={g.get('runs_cleanly')} prints_spec={g.get('prints_spec')}" if g else ""),
                  flush=True)
    out["finished"] = time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime())
    save_json(args.out, out)
    left = [k for k, v in items.items() if not v.get("done")]
    print(f"done: {sum(1 for v in items.values() if v.get('done'))} items, {len(left)} to retry on resume")
    return 0 if not left else 3


# --------------------------------------------------------------------------- oracle

def collect_specs(run_paths: list[pathlib.Path]) -> dict[str, dict[str, Any]]:
    specs: dict[str, dict[str, Any]] = {}
    for p in run_paths:
        run = load_json(p, None)
        if not run:
            raise SystemExit(f"no run at {p}")
        for key, item in sorted(run["items"].items()):
            if item.get("spec") and item.get("spec_sha256"):
                specs.setdefault(item["spec_sha256"], item["spec"])
    return specs


def load_oracle_config(path: pathlib.Path) -> dict[str, Any]:
    """A dated oracle file that replaces the category file's `oracle` block for the oracle step, so the oracle can
    change after the first measured run without a new category file (which would orphan the runs made with it)."""
    doc = json.loads(path.read_text(encoding="utf-8"))
    for key in ("version", "rule", "models"):
        if key not in doc:
            raise SystemExit(f"{path}: missing {key!r}")
    if len(doc["models"]) != 2:
        raise SystemExit(f"{path}: the oracle needs exactly two models")
    doc["_sha256"] = adb.sha256_file(path)
    doc["_path"] = adb.display_path(path)
    return doc


def cmd_oracle(args: argparse.Namespace) -> int:
    cats = load_categories(args.categories)
    oc = load_oracle_config(args.oracle_config) if args.oracle_config else cats["oracle"]
    oc_id = {"path": oc["_path"], "sha256": oc["_sha256"]} if args.oracle_config else None
    dests = load_destinations(args.oracle_destinations)
    allowed = set(oc["models"])
    if len(dests) != 2 or {d.model for d in dests} != allowed:
        raise SystemExit(f"oracle needs exactly the oracle file's two models {sorted(allowed)}; "
                         f"the destinations name {[d.model for d in dests]}")
    specs = collect_specs(args.run)
    out = load_json(args.out, None) or {"schema": SCHEMA, "step": "oracle", "categories_sha256": cats["_sha256"],
                                         "oracle_config": oc_id, "models": sorted(allowed), "specs": {}}
    if out.get("categories_sha256") != cats["_sha256"]:
        raise SystemExit("resume: the category file changed")
    if out.get("oracle_config") != oc_id:
        raise SystemExit("resume: the oracle file changed")
    sandbox = adb.baseline_sandbox_info()
    out["sandbox"] = sandbox
    # Model by model, not specification by specification: a queue that serves one model at a time on a
    # machine would otherwise swap models on every call. The category file may fix the order, call the second
    # model only where the first ran cleanly (the verdict is unresolved otherwise), and retry a reply that held
    # no program at the next seeds.
    order = oc.get("order") or [d.model for d in dests]
    dests = sorted(dests, key=lambda d: order.index(d.model))
    gate = bool(oc.get("second_only_if_first_ran"))
    retries = int(oc.get("no_program_retries", 0))
    for i, dest in enumerate(dests):
        for sha, spec in specs.items():
            rec = out["specs"].setdefault(sha, {"title": spec["title"], "impls": {}})
            if gate and i > 0:
                first = rec["impls"].get(dests[0].model) or {}
                frun = first.get("run") or {}
                if not (first.get("source_code") and not first.get("error") and frun.get("returncode") == 0
                        and not frun.get("timed_out")):
                    rec["impls"][dest.model] = {"skipped": f"{dests[0].model} has no clean run", "error": None}
                    save_json(args.out, out)
                    continue
            got = rec["impls"].get(dest.model)
            if got and not got.get("error") and not got.get("skipped"):
                continue
            prompt = oracle_prompt(spec) + (oc.get("prompt_suffix") or {}).get(dest.model, "")
            temperature = args.temperature if args.temperature is not None else dest.temperature
            tries: list[dict[str, Any]] = []
            for attempt in range(retries + 1):
                reply = call_model(prompt, dest, temperature, args.seed + attempt, args.max_tokens)
                code = "" if reply["error"] else python_from_reply(reply["text"])
                no_program = not reply["error"] and not code.strip()  # e.g. a budget spent thinking
                tries.append({"seed": args.seed + attempt, "elapsed": reply.get("elapsed"),
                              "finish_reason": reply.get("finish_reason"), "no_program": no_program,
                              "error": reply["error"]})
                if not no_program:
                    break
            impl: dict[str, Any] = {"reply": reply, "error": reply["error"], "temperature": temperature,
                                    "seed": args.seed + attempt, "tries": tries}
            if no_program:  # retried again on resume
                impl["error"] = f"no program after {len(tries)} tries (finish_reason {reply.get('finish_reason')})"
            if not impl["error"]:
                impl["source_code"] = code
                impl["copied"] = list(copied_lines(code, spec["expected_stdout"]))
                task = adb.Task(task_id="oracle_" + sha[:12], title=spec["title"], prompt="",
                                expected_stdout=spec["expected_stdout"], timeout_seconds=args.timeout_seconds)
                run = adb.run_python_task(task, code)
                impl["run"] = {k: run.get(k) for k in ("returncode", "stdout", "stderr", "timed_out", "infra_failed")}
                if run.get("infra_failed"):
                    impl["error"] = "infra: " + (run.get("stderr") or "")[:300]
            rec["impls"][dest.model] = impl
            save_json(args.out, out)
            print(f"{dest.model} {sha[:12]}: {impl['error'] or 'returncode ' + str((impl.get('run') or {}).get('returncode'))}",
                  flush=True)
    for sha, spec in specs.items():
        rec = out["specs"][sha]
        rec["verdict"] = oracle_verdict(spec, rec, sorted(allowed))
        print(f"{sha[:12]} {spec['title'][:50]!r}: {rec['verdict']}", flush=True)
    save_json(args.out, out)
    left = sum(1 for r in out["specs"].values() for m in allowed if (r["impls"].get(m) or {}).get("error"))
    print(f"done: {len(out['specs'])} specifications, {left} implementations to retry on resume")
    return 0 if not left else 3


def oracle_verdict(spec: dict[str, Any], rec: dict[str, Any], models: list[str]) -> str:
    outs = []
    for m in models:
        impl = rec["impls"].get(m) or {}
        run = impl.get("run") or {}
        if impl.get("error") or not impl.get("source_code") or run.get("returncode") != 0 or run.get("timed_out"):
            return "unresolved"
        got, of = impl.get("copied") or (0, 0)
        if of and got * 2 > of:  # most digit-bearing claimed lines held as fixed strings: not an implementation
            return "unresolved"
        outs.append(normalize_output(run.get("stdout") or ""))
    if all(o == normalize_output(spec["expected_stdout"]) for o in outs):
        return "confirmed"
    if outs[0] == outs[1]:
        return "spec_wrong"
    return "unresolved"


# --------------------------------------------------------------------------- report

_SHINGLE_TOKEN_RE = re.compile(r"[A-Za-z_]\w*|\d+|[^\sA-Za-z_\d]")


def shingles(source: str, k: int = 5) -> set[tuple[str, ...]]:
    toks = _SHINGLE_TOKEN_RE.findall(strip_comments(source))
    return {tuple(toks[i:i + k]) for i in range(max(0, len(toks) - k + 1))}


def load_corpus(paths: list[pathlib.Path]) -> list[tuple[str, set[tuple[str, ...]]]]:
    corpus = []
    for p in paths:
        for line in p.read_text(encoding="utf-8").splitlines():
            if not line.strip():
                continue
            rec = json.loads(line)
            for msg in rec.get("messages") or []:
                if msg.get("role") == "assistant" and isinstance(msg.get("content"), str):
                    sh = shingles(msg["content"])
                    if sh:
                        corpus.append((str(rec.get("id")), sh))
    return corpus


def nearest(source: str, corpus: list[tuple[str, set[tuple[str, ...]]]]) -> tuple[float, str | None]:
    sh = shingles(source)
    if not sh or not corpus:
        return 0.0, None
    best, best_id = 0.0, None
    for rid, other in corpus:
        inter = len(sh & other)
        if not inter:
            continue
        j = inter / len(sh | other)
        if j > best:
            best, best_id = j, rid
    return best, best_id


def pct(a: int, b: int) -> str:
    return f"{a} of {b}" + (f" ({100.0 * a / b:.0f}%)" if b else "")


def primary_code(grade: dict[str, Any]) -> str | None:
    diags = grade.get("compile_diagnostics") if not grade.get("compiled") else (grade.get("run") or {}).get("diagnostics")
    d = adb.primary_error_diagnostic(diags) if diags else None
    return (d or {}).get("code") if d else None


def primary_message(grade: dict[str, Any]) -> str:
    diags = grade.get("compile_diagnostics") if not grade.get("compiled") else (grade.get("run") or {}).get("diagnostics")
    d = adb.primary_error_diagnostic(diags) if diags else None
    if d:
        return d.get("message") or ""
    return grade.get("compile_stderr") or ((grade.get("run") or {}).get("stderr") or "")


def summarize_run(run: dict[str, Any], cats: dict[str, Any], oracle: dict[str, Any] | None,
                  corpus: list[tuple[str, set[tuple[str, ...]]]] | None) -> dict[str, Any]:
    feats = cats["features"]
    flag_at = float(cats.get("near_duplicate", {}).get("flag_at", 0.5))
    rows = []
    for key, item in sorted(run["items"].items()):
        spec = item.get("spec")
        grade = item.get("grade") or {}
        verdict = None
        if spec and oracle:
            verdict = (oracle["specs"].get(item.get("spec_sha256")) or {}).get("verdict")
        src = item.get("source_code") or ""
        used = features_used(src, feats) if src else {}
        cat = next(c for c in cats["categories"] if c["id"] == item["category"])
        req = cat["requires"]
        near = nearest(src, corpus) if (src and corpus) else (0.0, None)
        code = primary_code(grade) if grade and not grade.get("prints_spec") else None
        msg = primary_message(grade) if grade and not grade.get("runs_cleanly") else ""
        rows.append({
            "key": key, "category": item["category"], "done": bool(item.get("done")),
            "spec_ok": spec is not None, "title": (spec or {}).get("title"),
            "no_program": bool(grade.get("no_program")),
            "compiled": bool(grade.get("compiled")), "runs_cleanly": bool(grade.get("runs_cleanly")),
            "prints_spec": bool(grade.get("prints_spec")), "prints_spec_exact": bool(grade.get("prints_spec_exact")),
            "verdict": verdict,
            "required_used": sum(1 for f in req if used.get(f)), "required": len(req),
            "features": sorted(f for f, v in used.items() if v),
            "contract_stop": bool(code and code.startswith("CON-")),
            "code": code, "message": msg[:300],
            "near_dup": round(near[0], 3), "near_dup_id": near[1], "near_dup_flag": near[0] >= flag_at,
            "lines": len([ln for ln in src.splitlines() if ln.strip()]),
        })
    return {"rows": rows}


def ladder(rows: list[dict[str, Any]]) -> dict[str, Any]:
    n = len(rows)
    spec = [r for r in rows if r["spec_ok"]]
    conf = [r for r in spec if r["verdict"] == "confirmed"]
    return {
        "items": n,
        "spec_ok": len(spec),
        "no_program": sum(r["no_program"] for r in spec),
        "compiled": sum(r["compiled"] for r in spec),
        "runs_cleanly": sum(r["runs_cleanly"] for r in spec),
        "prints_spec": sum(r["prints_spec"] for r in spec),
        "confirmed": len(conf),
        "spec_wrong": sum(1 for r in spec if r["verdict"] == "spec_wrong"),
        "unresolved": sum(1 for r in spec if r["verdict"] == "unresolved"),
        "no_verdict": sum(1 for r in spec if r["verdict"] is None),
        "matches_oracle": sum(r["prints_spec"] for r in conf),
        "silent_wrong": sum(1 for r in conf if r["runs_cleanly"] and not r["prints_spec"]),
        "clean_on_confirmed": sum(r["runs_cleanly"] for r in conf),
        "self_consistent_wrong": sum(1 for r in spec if r["verdict"] == "spec_wrong" and r["prints_spec"]),
        "contract_stops": sum(r["contract_stop"] for r in spec),
        "required_used": sum(r["required_used"] for r in spec if r["compiled"] or r["lines"]),
        "required_total": sum(r["required"] for r in spec if r["compiled"] or r["lines"]),
        "near_dup_flagged": sum(r["near_dup_flag"] for r in spec),
    }


def render_markdown(runs: list[tuple[str, dict[str, Any], dict[str, Any]]], cats: dict[str, Any],
                    oracle: dict[str, Any] | None) -> str:
    out = [f"# Open-ended programs (I9): {cats['version']}", ""]
    out.append(f"Category file `{cats['_path']}` (sha256 {cats['_sha256'][:16]}). "
               "Reported, not deciding (D98). First attempt only; no repairs.")
    if oracle is None:
        out.append("")
        out.append("**No oracle file was given: the last ladder step and the silent-wrong share are not measured.**")
    out.append("")
    out.append("A reply with no program (for example a budget spent on hidden reasoning) counts as not compiling; the per-run sections count them.")
    out.append("")
    out.append("| Run | Items | Spec parsed | Compiles | Runs cleanly | Prints its spec's output | Confirmed specs | Matches the oracle | Silent wrong (of confirmed) | Spec wrong / unresolved | Self-consistent but wrong | Required features used | Near-duplicates |")
    out.append("|---|---|---|---|---|---|---|---|---|---|---|---|---|")
    for name, run, summ in runs:
        L = ladder(summ["rows"])
        s = L["spec_ok"]
        out.append(
            f"| {name} | {L['items']} | {L['spec_ok']} | {pct(L['compiled'], s)} | {pct(L['runs_cleanly'], s)} | "
            f"{pct(L['prints_spec'], s)} | {L['confirmed']} | {pct(L['matches_oracle'], L['confirmed'])} | "
            f"{pct(L['silent_wrong'], L['confirmed'])} | {L['spec_wrong']} / {L['unresolved']} | {L['self_consistent_wrong']} | "
            f"{pct(L['required_used'], L['required_total'])} | {L['near_dup_flagged']} |")
    out.append("")
    for name, run, summ in runs:
        out.append(f"## {name}")
        out.append("")
        out.append(f"Model `{run.get('model')}`, guide `{run.get('docs')}`, grader `{run.get('aether_version')}` "
                   f"(sha256 {str(run.get('aether_sha256'))[:16]}). Replies with no program: {ladder(summ['rows'])['no_program']}.")
        out.append("")
        out.append("| Category | Spec parsed | Compiles | Runs cleanly | Prints its spec's output | Confirmed | Matches the oracle | Silent wrong | Required features used | Contract stops |")
        out.append("|---|---|---|---|---|---|---|---|---|---|")
        by = defaultdict(list)
        for r in summ["rows"]:
            by[r["category"]].append(r)
        for cat in cats["categories"]:
            rows = by.get(cat["id"], [])
            if not rows:
                continue
            L = ladder(rows)
            s = L["spec_ok"]
            out.append(f"| {cat['name']} | {L['spec_ok']} of {L['items']} | {pct(L['compiled'], s)} | {pct(L['runs_cleanly'], s)} | "
                       f"{pct(L['prints_spec'], s)} | {L['confirmed']} | {pct(L['matches_oracle'], L['confirmed'])} | "
                       f"{pct(L['silent_wrong'], L['confirmed'])} | {pct(L['required_used'], L['required_total'])} | {L['contract_stops']} |")
        out.append("")
        codes = Counter(r["code"] or ("no program" if r["no_program"] else "(no code)" if not r["runs_cleanly"] else "ran, wrong output")
                        for r in summ["rows"] if r["spec_ok"] and not r["prints_spec"])
        out.append("Failing programs by first diagnostic: " + (", ".join(f"{c} {n}" for c, n in codes.most_common(15)) or "none") + ".")
        invented = Counter()
        for r in summ["rows"]:
            m = re.search(r"identifier '([^']+)' not in scope", r["message"] or "")
            if m:
                invented[m.group(1)] += 1
        if invented:
            out.append("")
            out.append("Names not in scope (what it reached for): " + ", ".join(f"`{k}` {v}" for k, v in invented.most_common(20)) + ".")
        feats = Counter(f for r in summ["rows"] if r["spec_ok"] for f in r["features"])
        out.append("")
        out.append("Features in its programs (any category): " + ", ".join(f"{k} {v}" for k, v in feats.most_common()) + ".")
        flagged = [r for r in summ["rows"] if r["near_dup_flag"]]
        if flagged:
            out.append("")
            out.append("Near-duplicates of a training record: " + ", ".join(f"{r['key']} ({r['near_dup']:.2f}, `{r['near_dup_id']}`)" for r in flagged) + ".")
        out.append("")
    return "\n".join(out) + "\n"


def cmd_report(args: argparse.Namespace) -> int:
    cats = load_categories(args.categories)
    oracle = load_json(args.oracle, None) if args.oracle else None
    corpus = load_corpus(args.corpus) if args.corpus else None
    runs = []
    for p in args.run:
        run = load_json(p, None)
        if run.get("categories_sha256") != cats["_sha256"]:
            raise SystemExit(f"{p} was made with another category file")
        name = args.names[len(runs)] if args.names and len(args.names) > len(runs) else p.stem
        runs.append((name, run, summarize_run(run, cats, oracle, corpus)))
    md = render_markdown(runs, cats, oracle)
    if args.out_md:
        args.out_md.write_text(md, encoding="utf-8")
    if args.out_json:
        save_json(args.out_json, {"schema": SCHEMA, "step": "report", "categories_sha256": cats["_sha256"],
                                  "runs": {n: {"ladder": ladder(s["rows"]), "rows": s["rows"]} for n, _, s in runs}})
    sys.stdout.write(md)
    return 0


# --------------------------------------------------------------------------- main

def main(argv: list[str] | None = None) -> int:
    default_cats = REPO_ROOT / "bench" / "open_programs" / "categories-20261211.json"
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    sub = ap.add_subparsers(dest="cmd", required=True)

    g = sub.add_parser("generate", help="specifications and programs from the model under test")
    g.add_argument("--categories", type=pathlib.Path, default=default_cats)
    g.add_argument("--destinations-config", type=pathlib.Path, required=True)
    g.add_argument("--docs", default="none", help="none, or a guide variant (medium for an untrained base)")
    g.add_argument("--doc-path", type=pathlib.Path, help="the guide file, when not the checkout's own")
    g.add_argument("--aether-bin", required=True)
    g.add_argument("--aether-bin-sha256")
    g.add_argument("--sandbox-deny", default="net,proc", help="the benchmark's default")
    g.add_argument("--timeout-seconds", type=int, default=20)
    g.add_argument("--max-tokens", type=int, default=None)
    g.add_argument("--limit-per-category", type=int, default=None, help="for a trial only")
    g.add_argument("--only", help="comma-separated category ids, for a trial only")
    g.add_argument("--out", type=pathlib.Path, required=True)

    o = sub.add_parser("oracle", help="Python implementations by the two oracle models")
    o.add_argument("--categories", type=pathlib.Path, default=default_cats)
    o.add_argument("--oracle-destinations", type=pathlib.Path, required=True)
    o.add_argument("--oracle-config", type=pathlib.Path, default=None,
                   help="a dated oracle file used in place of the category file's oracle block")
    o.add_argument("--run", type=pathlib.Path, action="append", required=True)
    o.add_argument("--temperature", type=float, default=None, help="default: each destination's own")
    o.add_argument("--seed", type=int, default=42)
    o.add_argument("--max-tokens", type=int, default=None)
    o.add_argument("--timeout-seconds", type=int, default=20)
    o.add_argument("--out", type=pathlib.Path, required=True)

    r = sub.add_parser("report", help="the ladder and the side measures")
    r.add_argument("--categories", type=pathlib.Path, default=default_cats)
    r.add_argument("--run", type=pathlib.Path, action="append", required=True)
    r.add_argument("--names", nargs="*")
    r.add_argument("--oracle", type=pathlib.Path)
    r.add_argument("--corpus", type=pathlib.Path, action="append")
    r.add_argument("--out-md", type=pathlib.Path)
    r.add_argument("--out-json", type=pathlib.Path)

    args = ap.parse_args(argv)
    if args.cmd == "generate":
        return cmd_generate(args)
    if args.cmd == "oracle":
        return cmd_oracle(args)
    return cmd_report(args)


if __name__ == "__main__":
    sys.exit(main())
