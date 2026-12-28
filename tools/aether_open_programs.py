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

I9-F, the fixed-specification lap (D126), is the deciding form: every model
writes programs for one frozen set of judge-confirmed specifications, so two
models are compared item by item.

  generate --specs-only    a spec writer (a model neither under test nor a
            judge) writes specifications only, as the first step above.
  oracle    as above, over the writer's run.
  freeze    per category, the first N specifications in index order that the
            oracle confirmed, written to a dated fixed-spec file.
  generate --specs FILE    the model under test writes one program per frozen
            specification, with the benchmark's first-attempt prompt (as the
            second step above). No oracle is needed: the expected stdout is
            already confirmed.
  report --specs FILE      passes per run and category (prints the confirmed
            output, and does not hold most of its digit-bearing lines as fixed
            strings), and --pair NEW:OLD paired differences with a bootstrap
            interval and McNemar's exact test.

The tool lap (docs/proposals/2026-12-28-piece-checking.md) is I9-F with tools:
`generate --specs FILE --arm a1|a2|a1-lookup` lets the model call tools before its
final program, through a plain-text protocol that works with every destination
kind (one growing prompt per turn, the reply's `TOOL: <name>` line asks for a
tool). Arm a0 is today's first attempt; a1 has check_program and run_program; a2
is a1 plus check_piece; a1-lookup is a1 plus lookup, which answers a builtin's
name or a topic from the guides (all in tools/aether_runner.py). The arms differ
only in the tool list. Reported, not deciding, until a decision row adopts the lap.

The programs are model outputs and do not become training data without the
owner's decision (D98). The frozen specifications never become training data
and are never read for task writing.
"""

from __future__ import annotations

import argparse
import dataclasses
import json
import math
import pathlib
import random
import re
import sys
import tempfile
import textwrap
import time
from collections import Counter, defaultdict
from typing import Any

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import aether_doc_bench as adb  # noqa: E402
import aether_runner as runner  # noqa: E402

REPO_ROOT = adb.REPO_ROOT
SCHEMA = "aether-open-programs/1"
FIXED_SCHEMA = "aether-open-programs-fixed/1"
SPEC_FIELDS = ("title", "specification", "expected_stdout")


def spec_sha256(spec: dict[str, Any]) -> str:
    """The specification's identity, as the oracle keys it."""
    return adb.sha256_text(json.dumps({k: spec[k] for k in SPEC_FIELDS}, sort_keys=True))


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


def is_copied(copied: Any) -> bool:
    """More than half of the digit-bearing expected lines held as fixed strings: printed, not computed."""
    got, of = copied or (0, 0)
    return bool(of and got * 2 > of)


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


def program_step(key: str, spec: dict[str, Any], dest: adb.Destination, doc_name: str, doc_text: str,
                 cats: dict[str, Any], args: argparse.Namespace, item: dict[str, Any]) -> bool:
    """The model under test writes the program for one specification in a fresh call, with the benchmark's own
    first-attempt prompt, and the program is graded. False when the call failed (the item is retried on resume)."""
    task = adb.Task(task_id=f"open_{key}", title=spec["title"], prompt=spec["specification"],
                    expected_stdout=spec["expected_stdout"])
    pp = adb.build_prompt(doc_name, doc_text, task)
    pc = cats.get("program_call", {})
    if ARMS.get(getattr(args, "arm", "a0") or "a0"):
        return tool_program_step(key, spec, task, pp, dest, pc, args, item)
    preply = call_model(pp, dest, float(pc.get("temperature", 0.0)), pc.get("seed", 42), args.max_tokens)
    item["program_reply"] = preply
    if preply["error"]:
        return False
    grade_reply(key, spec, preply["text"], args, item)
    return True


def grade_reply(key: str, spec: dict[str, Any], text: str | None, args: argparse.Namespace,
                item: dict[str, Any]) -> None:
    """Grade the program in a final reply (None: no program, as after a tool-call overrun)."""
    source = adb.sanitize_code(text or "", "aether") if text is not None else ""
    item["source_code"] = source
    if source.strip():
        item["grade"] = grade_program(f"open_{key}".replace("-", "_"), source, spec["expected_stdout"], args)
        item["copied"] = list(copied_lines(source, spec["expected_stdout"]))
    else:  # e.g. the budget went on hidden reasoning: no program, which counts as not compiling
        item["grade"] = {"compiled": False, "no_program": True, "runs_cleanly": False, "prints_spec": False,
                         "prints_spec_exact": False, "compile_stderr": "", "compile_diagnostics": None}


# --------------------------------------------------------------------------- the tool lap

TOOL_PROTOCOL = "aether-tools/1"
ARMS: dict[str, tuple[str, ...]] = {
    "a0": (),
    "a1": ("check_program", "run_program"),
    "a2": ("check_program", "run_program", "check_piece"),
    "a1-lookup": ("check_program", "run_program", "lookup"),   # a3 is kept for run_function
}
TOOL_CALLS_DEFAULT = 6
TRANSCRIPT_LIMIT = 24000      # characters of earlier turns in a prompt; the oldest go first
REQUEST_ECHO_LIMIT = 8000     # characters of one earlier request's input, as adb's repair prompt keeps a program

TOOL_DESCRIPTIONS = {
    "check_program": ("check_program: the input is a complete program. It is compiled but not run; the result is "
                      "\"compiles\" or its diagnostics."),
    "run_program": ("run_program: the input is a complete program. It is compiled and run as the grader runs it; the "
                    "result is its exit status, stdout and stderr."),
    "check_piece": ("check_piece: the input is one or more declarations (`fn`, `type`, `const`), then a line "
                    "`CONTEXT:`, then what they use: the rest of the program so far, or signatures such as "
                    "`fn weight(x: Int) -> Int` for functions not written yet (it may be empty). The piece is compiled "
                    "against the context, with every function body in the context replaced by a stub, and needs no "
                    "`main`; the result is \"compiles\" or the piece's diagnostics."),
    "lookup": ("lookup: the input is the name of a builtin or a topic, such as `split` or `maps`, not a program. The "
               "result comes from the Aether guide: the builtin's signature and what it does, the closest builtins "
               "when none has that name, or the guide's section on the topic."),
}

_TOOL_LINE_RE = re.compile(r"^[ \t>*_`#-]*TOOL:[ \t*_`]*([A-Za-z_]+)[ \t*_`]*$", re.M)
_LOOKUP_LINE_RE = re.compile(r"^[ \t>*_`#-]*TOOL:[ \t*_`]*lookup\b[ \t*_`:]*(.*)$", re.M)  # its input may be on the line
_CONTEXT_LINE_RE = re.compile(r"^[ \t*_`#]*CONTEXT:[ \t*_`]*", re.M)  # code may follow on the same line


def parse_tool_request(raw: str | None, tools: tuple[str, ...] = ()) -> dict[str, str] | None:
    """The tool request in a reply, or None when the reply is a final program. A request is a line
    `TOOL: <name>` (markdown around it tolerated) followed by the input; check_piece's input splits at a
    line `CONTEXT:`. Code fences around an input are dropped, as from a program. In an arm whose `tools` have
    lookup, its input is a name or a topic, kept as text, and may stand on the `TOOL:` line."""
    text = adb.strip_reasoning_block(adb.decode_bytelevel_artifacts(raw or ""))
    end = text.find(adb.OUTPUT_END_MARKER)
    if end != -1:
        text = text[:end]
    m = _TOOL_LINE_RE.search(text)
    lm = _LOOKUP_LINE_RE.search(text) if "lookup" in tools else None
    if lm and (not m or lm.start() <= m.start()):
        rest = text[lm.end():]
        after = re.search(r"^[ \t>*_`#-]*TOOL:", rest, re.M)  # one call per reply: the first
        return {"tool": "lookup", "query": f"{lm.group(1)}\n{rest[:after.start()] if after else rest}".strip()}
    if not m:
        return None
    name, body = m.group(1), text[m.end():]
    if name == "check_piece":
        cm = _CONTEXT_LINE_RE.search(body)
        piece, context = (body[:cm.start()], body[cm.end():]) if cm else (body, "")
        return {"tool": name, "piece": adb.sanitize_code(piece, "aether"),
                "context": adb.sanitize_code(context, "aether")}
    return {"tool": name, "program": adb.sanitize_code(body, "aether")}


def render_request(req: dict[str, str]) -> str:
    """A request as the transcript shows it again: the canonical form, each input capped."""
    lim = REQUEST_ECHO_LIMIT
    if req["tool"] == "check_piece":
        return (f"TOOL: check_piece\n{adb.truncate_for_prompt(req.get('piece', ''), lim)}\nCONTEXT:\n"
                f"{adb.truncate_for_prompt(req.get('context', ''), lim)}")
    return f"TOOL: {req['tool']}\n{adb.truncate_for_prompt(req.get('program', req.get('query', '')), lim)}"


def tool_prompt(base_prompt: str, tools: tuple[str, ...], budget: int, turns: list[dict[str, Any]],
                left: int) -> str:
    """The first-attempt prompt with its final label replaced by the tool block, the earlier turns and
    the calls left."""
    label = base_prompt.rfind("Aether source:")
    head = base_prompt[:label] if label != -1 else base_prompt + "\n"
    out = [head.rstrip("\n"), "",
           f"Tools: before your final program you may make up to {budget} tool calls, one per reply. To make one, "
           f"reply with a line `TOOL: <name>`, then the tool's input, then a final line containing exactly "
           f"`{adb.OUTPUT_END_MARKER}`; the result comes in the next prompt. Any reply without a `TOOL:` line is "
           "your final program and is graded as it stands. The tools:"]
    out.extend(f"- {TOOL_DESCRIPTIONS[t]}" for t in tools)
    if turns:
        blocks = [f"[Your reply {t['turn'] + 1}]\n{render_request(t['request'])}\n[Result {t['turn'] + 1}]\n{t['result']}"
                  for t in turns]
        dropped = 0
        while len(blocks) > 1 and sum(len(b) + 2 for b in blocks) > TRANSCRIPT_LIMIT:
            blocks.pop(0)
            dropped += 1
        out += ["", "Your earlier tool calls and their results:", ""]
        if dropped:
            out += [f"[{dropped} earlier tool call{'s' if dropped != 1 else ''} omitted]", ""]
        out.append("\n\n".join(blocks))
    out.append("")
    if left > 0:
        out.append(f"Tool calls left: {left}. Reply with one tool call or with your final program.")
    else:
        out.append("No tool calls are left: reply with your final program. A tool call now counts as no program.")
    out += ["", "Your reply:", ""]
    return "\n".join(out)


def tool_program_step(key: str, spec: dict[str, Any], task: adb.Task, base_prompt: str, dest: adb.Destination,
                      pc: dict[str, Any], args: argparse.Namespace, item: dict[str, Any]) -> bool:
    """program_step for a tool arm: turns until a reply holds no tool request, at most budget + 1 calls.
    Turn t uses the program call's seed + t at its temperature. False when a call failed (retried on resume)."""
    tools = ARMS[args.arm]
    budget = int(args.tool_calls)
    flags = adb.aether_flags(args, task)
    temperature = float(pc.get("temperature", 0.0))
    seed0 = pc.get("seed", 42)
    turns: list[dict[str, Any]] = []
    item.pop("overrun", None)
    final_text: str | None = None
    for t in range(budget + 1):
        left = budget - t
        prompt = tool_prompt(base_prompt, tools, budget, turns, left)
        reply = call_model(prompt, dest, temperature, None if seed0 is None else int(seed0) + t, args.max_tokens)
        item["program_reply"] = reply
        if reply["error"]:
            item["turns"] = turns
            return False
        req = parse_tool_request(reply["text"], tools)
        if req is None:
            final_text = reply["text"] or ""
            break
        if left == 0:
            item["overrun"] = True
            break
        if req["tool"] in tools:
            result = runner.run_tool(req["tool"], req, args.aether_bin, flags, args.timeout_seconds)
        else:
            result = {"text": f"no tool named {req['tool']} here; the tools are: {', '.join(tools)}",
                      "meta": {"unknown_tool": True}}
        turns.append({"turn": t, "reply": reply, "tool": req["tool"], "request": req,
                      "prompt_sha256": adb.sha256_text(prompt), "result": result["text"], "meta": result["meta"]})
    item["turns"] = turns
    item["tool_calls"] = len(turns)
    grade_reply(key, spec, final_text, args, item)
    return True


def cmd_generate(args: argparse.Namespace) -> int:
    cats = load_categories(args.categories)
    fixed = load_fixed_specs(args.specs, cats) if args.specs else None
    if fixed and args.specs_only:
        raise SystemExit("--specs (programs for frozen specifications) and --specs-only (a spec writer) exclude each other")
    mode = "fixed" if fixed else ("specs_only" if args.specs_only else None)
    if ARMS[args.arm] and not fixed:
        raise SystemExit(f"--arm {args.arm} (the tool lap) takes --specs: tools are an I9-F lap")
    if args.tool_calls < 1:
        raise SystemExit("--tool-calls must be at least 1")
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
    # Only the modes and settings that differ from the first measured runs add keys, so those runs resume unchanged.
    if mode:
        header["mode"] = mode
    if args.seed_base is not None:
        header["spec_seed_base"] = args.seed_base
    if fixed:
        header.update(specs_file=pathlib.Path(fixed["_path"]).name, specs_version=fixed["version"],
                      specs_sha256=fixed["_sha256"])
    if ARMS[args.arm]:
        header.update(arm=args.arm, tools=list(ARMS[args.arm]), tool_calls_max=args.tool_calls,
                      tool_protocol=TOOL_PROTOCOL)
        if "lookup" in ARMS[args.arm]:
            header["lookup_sha256"] = runner.lookup_sha256()  # the guides it answers from
    if out is None:
        out = {**header, "started": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()), "items": {}}
    else:
        for key in ("categories_sha256", "destination", "model", "docs", "doc_sha256", "aether_sha256",
                    "mode", "spec_seed_base", "specs_sha256", "arm", "tools", "tool_calls_max", "tool_protocol",
                    "lookup_sha256"):
            if out.get(key) != header.get(key):
                raise SystemExit(f"resume: {key} differs ({out.get(key)!r} in {args.out}, {header.get(key)!r} now)")
    items = out["items"]
    if fixed:
        generate_fixed(args, cats, fixed, dest, doc_name, doc_text, out)
    else:
        generate_open(args, cats, dest, doc_name, doc_text, out, specs_only=args.specs_only)
    out["finished"] = time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime())
    save_json(args.out, out)
    left = [k for k, v in items.items() if not v.get("done")]
    print(f"done: {sum(1 for v in items.values() if v.get('done'))} items, {len(left)} to retry on resume")
    return 0 if not left else 3


def generate_open(args: argparse.Namespace, cats: dict[str, Any], dest: adb.Destination, doc_name: str,
                  doc_text: str, out: dict[str, Any], specs_only: bool) -> None:
    """The model writes its own specifications, then (unless specs_only) a program for each."""
    items = out["items"]
    n = args.per_category or args.limit_per_category or cats["programs_per_category"]
    sc = cats["spec_call"]
    seed_base = args.seed_base if args.seed_base is not None else int(sc["seed_base"])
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
            seed = seed_base + 1000 * ci + i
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
                item["spec_sha256"] = spec_sha256(spec)
                if not specs_only and not program_step(key, spec, dest, doc_name, doc_text, cats, args, item):
                    items[key] = item
                    save_json(args.out, out)
                    print(f"{key}: program call failed: {item['program_reply']['error'][:160]}", flush=True)
                    continue
            item["done"] = True
            items[key] = item
            save_json(args.out, out)
            g = item.get("grade") or {}
            print(f"{key}: {'spec ok' if spec else 'spec unparsed (' + why + ')'}"
                  + (f"; compiles={g.get('compiled')} clean={g.get('runs_cleanly')} prints_spec={g.get('prints_spec')}" if g else ""),
                  flush=True)


def generate_fixed(args: argparse.Namespace, cats: dict[str, Any], fixed: dict[str, Any], dest: adb.Destination,
                   doc_name: str, doc_text: str, out: dict[str, Any]) -> None:
    """One program per frozen specification, in the file's order."""
    items = out["items"]
    only = set(args.only.split(",")) if args.only else None
    seen: Counter = Counter()
    for s in fixed["specs"]:
        cat = s["category"]
        if only and cat not in only:
            continue
        seen[cat] += 1
        if args.limit_per_category and seen[cat] > args.limit_per_category:
            continue
        key = s["id"]
        if (items.get(key) or {}).get("done"):
            continue
        spec = {k: s[k] for k in SPEC_FIELDS}
        item = {"category": cat, "index": s["index"], "spec": spec, "spec_sha256": s["spec_sha256"], "done": False}
        ok = program_step(key, spec, dest, doc_name, doc_text, cats, args, item)
        items[key] = item
        if not ok:
            save_json(args.out, out)
            print(f"{key}: program call failed: {item['program_reply']['error'][:160]}", flush=True)
            continue
        item["done"] = True
        save_json(args.out, out)
        g = item["grade"]
        tools = (f" tool_calls={item['tool_calls']}" + (" overrun" if item.get("overrun") else "")
                 if "tool_calls" in item else "")
        print(f"{key}: compiles={g.get('compiled')} clean={g.get('runs_cleanly')} prints_spec={g.get('prints_spec')}"
              f" copied={is_copied(item.get('copied'))}{tools}", flush=True)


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
        if is_copied(impl.get("copied")):  # most digit-bearing claimed lines held as fixed strings: not an implementation
            return "unresolved"
        outs.append(normalize_output(run.get("stdout") or ""))
    if all(o == normalize_output(spec["expected_stdout"]) for o in outs):
        return "confirmed"
    if outs[0] == outs[1]:
        return "spec_wrong"
    return "unresolved"


# --------------------------------------------------------------------------- I9-F: fixed specifications

def load_fixed_specs(path: pathlib.Path, cats: dict[str, Any]) -> dict[str, Any]:
    """A frozen fixed-spec file, checked: made under this category file, ids unique, every text unchanged."""
    doc = json.loads(path.read_text(encoding="utf-8"))
    for key in ("schema", "version", "categories_sha256", "writer", "oracle", "per_category", "specs"):
        if key not in doc:
            raise SystemExit(f"{path}: missing {key!r}")
    if doc["schema"] != FIXED_SCHEMA:
        raise SystemExit(f"{path}: schema {doc['schema']!r}, not {FIXED_SCHEMA!r}")
    if doc["categories_sha256"] != cats["_sha256"]:
        raise SystemExit(f"{path} was frozen under another category file")
    ids = [s["id"] for s in doc["specs"]]
    if len(set(ids)) != len(ids):
        raise SystemExit(f"{path}: repeated specification ids")
    known = {c["id"] for c in cats["categories"]}
    for s in doc["specs"]:
        if s["category"] not in known:
            raise SystemExit(f"{path}: {s['id']} names an unknown category {s['category']!r}")
        if spec_sha256(s) != s["spec_sha256"]:
            raise SystemExit(f"{path}: {s['id']}'s text does not match its spec_sha256")
    doc["_sha256"] = adb.sha256_file(path)
    doc["_path"] = adb.display_path(path)
    return doc


def cmd_freeze(args: argparse.Namespace) -> int:
    """Per category, the first N specifications in index order that both judges confirmed, from a spec writer's
    --specs-only runs and the oracle files that judged them."""
    cats = load_categories(args.categories)
    verdicts: dict[str, dict[str, Any]] = {}
    oracle_meta = None
    oracle_files = []
    for p in args.oracle:
        o = load_json(p, None)
        if not o:
            raise SystemExit(f"no oracle file at {p}")
        if o.get("categories_sha256") != cats["_sha256"]:
            raise SystemExit(f"{p} was made under another category file")
        meta = {"oracle_config": o.get("oracle_config"), "models": o.get("models")}
        if oracle_meta is None:
            oracle_meta = meta
        elif meta != oracle_meta:
            raise SystemExit(f"{p} was judged under another oracle file or other models")
        for sha, rec in o["specs"].items():
            if any((impl or {}).get("error") for impl in rec.get("impls", {}).values()):
                raise SystemExit(f"{p}: {sha[:12]} has an implementation to retry; resume the oracle first")
            verdicts[sha] = rec
        oracle_files.append({"file": p.name, "sha256": adb.sha256_file(p)})
    writer = None
    runs = []
    items: list[dict[str, Any]] = []
    for p in args.run:
        run = load_json(p, None)
        if not run:
            raise SystemExit(f"no run at {p}")
        if run.get("categories_sha256") != cats["_sha256"]:
            raise SystemExit(f"{p} was made with another category file")
        if run.get("mode") != "specs_only":
            raise SystemExit(f"{p} is not a spec writer's run (generate --specs-only)")
        w = {k: run.get(k) for k in ("destination", "model", "docs", "doc_sha256", "spec_seed_base")}
        if writer is None:
            writer = w
        elif w != writer:
            raise SystemExit(f"{p} was written by another writer or with other settings")
        runs.append({"file": p.name, "sha256": adb.sha256_file(p)})
        items.extend(run["items"].values())
    n = args.per_category
    counts: dict[str, dict[str, int]] = {}
    chosen: list[dict[str, Any]] = []
    short = []
    seen: set[str] = set()
    for cat in cats["categories"]:
        mine = sorted((it for it in items if it.get("category") == cat["id"]), key=lambda it: it["index"])
        c = Counter(written=len(mine))
        picked = []
        for it in mine:
            if not it.get("done"):
                raise SystemExit(f"{item_key(cat['id'], it['index'])} is not done; resume the writer first")
            spec = it.get("spec")
            if not spec:
                c["unparsed"] += 1
                continue
            sha = it["spec_sha256"]
            rec = verdicts.get(sha)
            if rec is None or not rec.get("verdict"):
                raise SystemExit(f"{item_key(cat['id'], it['index'])} has no verdict; judge every writer run first")
            c[rec["verdict"]] += 1
            if rec["verdict"] != "confirmed":
                continue
            if sha in seen:  # the same text twice: kept once
                c["repeat"] += 1
                continue
            seen.add(sha)
            if len(picked) < n:
                picked.append({"id": item_key(cat["id"], it["index"]), "category": cat["id"], "index": it["index"],
                               **{k: spec[k] for k in SPEC_FIELDS}, "spec_sha256": sha})
        counts[cat["id"]] = dict(c)
        if len(picked) < n:
            short.append(f"{cat['id']} ({len(picked)} of {n})")
        chosen.extend(picked)
    for cid, c in counts.items():
        print(f"{cid}: " + ", ".join(f"{k} {v}" for k, v in c.items()))
    if short:
        raise SystemExit("too few confirmed specifications: " + ", ".join(short)
                         + "; write more in those categories (--per-category) and judge them")
    doc = {
        "schema": FIXED_SCHEMA,
        "version": args.version,
        "written": time.strftime("%Y-%m-%d", time.gmtime()),
        "status": "frozen for I9-F (D126): a change makes a new dated file, never an edit of this one. "
                  "The specifications never become training data and are never read for task writing.",
        "categories_version": cats["version"],
        "categories_sha256": cats["_sha256"],
        "writer": {**(writer or {}), "runs": runs},
        "oracle": {**(oracle_meta or {}), "files": oracle_files},
        "selection": f"per category, the first {n} specifications in index order whose verdict is confirmed "
                     "(both judges' Python prints the expected stdout); a text written twice is kept once",
        "per_category": n,
        "counts": counts,
        "pass_rule": "a program passes when it compiles, exits 0 within the time limit, prints the expected stdout "
                     "(the category file's comparison), and does not hold more than half of the expected output's "
                     "digit-bearing lines as fixed strings",
        "specs": chosen,
    }
    save_json(args.out, doc)
    print(f"froze {len(chosen)} specifications ({n} per category) in {args.out}")
    return 0


def fixed_rows(run: dict[str, Any], fixed: dict[str, Any], cats: dict[str, Any]) -> list[dict[str, Any]]:
    feats = cats["features"]
    req_of = {c["id"]: c["requires"] for c in cats["categories"]}
    rows = []
    for s in fixed["specs"]:
        item = run["items"].get(s["id"]) or {}
        if not item.get("done"):
            rows.append({"id": s["id"], "category": s["category"], "missing": True, "passes": False})
            continue
        grade = item.get("grade") or {}
        src = item.get("source_code") or ""
        used = features_used(src, feats) if src else {}
        copied = bool(src) and is_copied(copied_lines(src, s["expected_stdout"]))
        prints = bool(grade.get("prints_spec"))
        clean = bool(grade.get("runs_cleanly"))
        rows.append({
            "id": s["id"], "category": s["category"], "missing": False,
            "no_program": bool(grade.get("no_program")), "compiled": bool(grade.get("compiled")),
            "runs_cleanly": clean, "prints_spec": prints, "copied": copied and prints,
            "passes": prints and not copied, "silent_wrong": clean and not prints,
            "code": primary_code(grade) if grade and not prints else None,
            "message": (primary_message(grade) if grade and not clean else "")[:300],
            "required_used": sum(1 for f in req_of[s["category"]] if used.get(f)), "required": len(req_of[s["category"]]),
            "features": sorted(f for f, v in used.items() if v),
            "lines": len([ln for ln in src.splitlines() if ln.strip()]),
            **tool_fields(item),
        })
    return rows


def tool_fields(item: dict[str, Any]) -> dict[str, Any]:
    """A tool-lap item's tool use, for its report row; nothing for a first-attempt item."""
    if "tool_calls" not in item:
        return {}
    turns = item.get("turns") or []
    replies = [t.get("reply") or {} for t in turns] + [item.get("program_reply") or {}]
    usage = [r.get("usage") for r in replies]
    return {
        "tool_calls": int(item["tool_calls"]),
        "tools_called": [t.get("tool") for t in turns],
        "check_piece_ok": sum(1 for t in turns if t.get("tool") == "check_piece" and (t.get("meta") or {}).get("ok")),
        "lookup_ok": sum(1 for t in turns if t.get("tool") == "lookup" and (t.get("meta") or {}).get("ok")),
        "overrun": bool(item.get("overrun")),
        "prompt_tokens": sum(int((u or {}).get("prompt_tokens") or 0) for u in usage),
        "completion_tokens": sum(int((u or {}).get("completion_tokens") or 0) for u in usage),
        "model_seconds": round(sum(float(r.get("elapsed") or 0) for r in replies), 1),
    }


def mcnemar_exact(b: int, c: int) -> float:
    """Two-sided exact McNemar p on the discordant pairs."""
    n = b + c
    if n == 0:
        return 1.0
    k = min(b, c)
    tail = sum(math.comb(n, i) for i in range(k + 1)) / 2 ** n
    return min(1.0, 2 * tail)


def paired_difference(new: list[bool], old: list[bool], seed: int = 7, resamples: int = 20000) -> dict[str, Any]:
    """new minus old in points, with a percentile bootstrap interval over the specifications."""
    n = len(new)
    diffs = [int(a) - int(b) for a, b in zip(new, old)]
    rng = random.Random(seed)
    boots = sorted(sum(diffs[rng.randrange(n)] for _ in range(n)) / n for _ in range(resamples))
    lo, hi = boots[int(0.025 * resamples)], boots[int(0.975 * resamples) - 1]
    new_only = sum(1 for a, b in zip(new, old) if a and not b)
    old_only = sum(1 for a, b in zip(new, old) if b and not a)
    return {"n": n, "both": sum(1 for a, b in zip(new, old) if a and b), "new_only": new_only, "old_only": old_only,
            "neither": sum(1 for a, b in zip(new, old) if not a and not b),
            "difference": 100.0 * sum(diffs) / n, "low": 100.0 * lo, "high": 100.0 * hi,
            "mcnemar_p": mcnemar_exact(new_only, old_only),
            "reading": "better" if lo > 0 else ("worse" if hi < 0 else "not separable")}


def tool_use_table(tool_runs: list[tuple[str, dict[str, Any], list[dict[str, Any]]]]) -> list[str]:
    out = [f"Tool use (budget per program in brackets). Passes after a tool call: of the programs whose final version "
           "came after at least one call.", "",
           "| Run | Arm | Calls | Mean per program | Programs using a tool | check_program | run_program | check_piece "
           "(compiles) | lookup (answered) | Overruns | Passes after a tool call | Tokens in / out | Model time |",
           "|---|---|---|---|---|---|---|---|---|---|---|---|---|"]
    for name, run, rows in tool_runs:
        done = [r for r in rows if not r["missing"]]
        calls = sum(r.get("tool_calls", 0) for r in done)
        used = [r for r in done if r.get("tool_calls")]
        per = Counter(t for r in done for t in r.get("tools_called", []))
        piece_ok = sum(r.get("check_piece_ok", 0) for r in done)
        lookup_ok = sum(r.get("lookup_ok", 0) for r in done)
        tin = sum(r.get("prompt_tokens", 0) for r in done)
        tout = sum(r.get("completion_tokens", 0) for r in done)
        out.append(f"| {name} | {run.get('arm')} ({run.get('tool_calls_max')}) | {calls} | "
                   f"{calls / len(done) if done else 0:.2f} | {pct(len(used), len(done))} | {per['check_program']} | "
                   f"{per['run_program']} | {per['check_piece']} ({piece_ok}) | "
                   f"{per['lookup']} ({lookup_ok}) | {sum(r.get('overrun', False) for r in done)} | "
                   f"{sum(r['passes'] for r in used)} of {len(used)} | "
                   + (f"{tin / 1000:.0f}K / {tout / 1000:.0f}K" if tin or tout else "not reported")
                   + f" | {sum(r.get('model_seconds', 0) for r in done) / 60:.0f} min |")
    out.append("")
    return out


def cmd_report_fixed(args: argparse.Namespace) -> int:
    cats = load_categories(args.categories)
    fixed = load_fixed_specs(args.specs, cats)
    runs = []
    for p in args.run:
        run = load_json(p, None)
        if not run:
            raise SystemExit(f"no run at {p}")
        if run.get("mode") != "fixed" or run.get("specs_sha256") != fixed["_sha256"]:
            raise SystemExit(f"{p} is not a run of {fixed['_path']} (generate --specs)")
        name = args.names[len(runs)] if args.names and len(args.names) > len(runs) else p.stem
        runs.append((name, run, fixed_rows(run, fixed, cats)))
    by_name = {name: rows for name, _, rows in runs}
    n = len(fixed["specs"])
    w = fixed["writer"]
    out = [f"# I9-F, fixed specifications: {fixed['version']}", ""]
    out.append(f"Fixed-spec file `{fixed['_path']}` (sha256 {fixed['_sha256'][:16]}): {n} specifications, "
               f"{fixed['per_category']} per category, written by `{w.get('model')}` (guide `{w.get('docs')}`) and confirmed "
               f"by both judges ({', '.join('`' + m + '`' for m in fixed['oracle'].get('models') or [])}). "
               "First attempt only; no repairs. Deciding (D126).")
    out.append("")
    tool_runs = [(name, run, rows) for name, run, rows in runs if run.get("tools")]
    if tool_runs:
        out.append("Runs of the tool lap (" + ", ".join(f"{name}: arm {run.get('arm')}" for name, run, _ in tool_runs)
                   + ") are not first attempts: the model may call tools before its final program. They are reported, "
                   "not deciding, until a decision row adopts the tool lap (docs/proposals/2026-12-28-piece-checking.md).")
        out.append("")
    out.append("A program passes when it compiles, runs cleanly and prints the confirmed output, without holding more "
               "than half of the output's digit-bearing lines as fixed strings (counted under Copied).")
    out.append("")
    out.append("| Run | Model | Guide | Passes | Compiles | Runs cleanly | Silent wrong | Copied output | No program | Required features used |")
    out.append("|---|---|---|---|---|---|---|---|---|---|")
    summary = {}
    for name, run, rows in runs:
        missing = sum(r["missing"] for r in rows)
        done = [r for r in rows if not r["missing"]]
        S = {"missing": missing, "passes": sum(r["passes"] for r in done), "compiled": sum(r["compiled"] for r in done),
             "runs_cleanly": sum(r["runs_cleanly"] for r in done), "silent_wrong": sum(r["silent_wrong"] for r in done),
             "copied": sum(r["copied"] for r in done), "no_program": sum(r["no_program"] for r in done),
             "required_used": sum(r["required_used"] for r in done if r["lines"]),
             "required_total": sum(r["required"] for r in done if r["lines"])}
        summary[name] = S
        label = name + (f" (incomplete: {missing} missing)" if missing else "")
        out.append(f"| {label} | `{run.get('model')}` | {run.get('docs')} | {pct(S['passes'], n)} | {pct(S['compiled'], n)} | "
                   f"{pct(S['runs_cleanly'], n)} | {S['silent_wrong']} | {S['copied']} | {S['no_program']} | "
                   f"{pct(S['required_used'], S['required_total'])} |")
    out.append("")
    out.append("Passes by category (of " + str(fixed["per_category"]) + "):")
    out.append("")
    out.append("| Category | " + " | ".join(name for name, _, _ in runs) + " |")
    out.append("|---|" + "---|" * len(runs))
    for cat in cats["categories"]:
        cells = [str(sum(r["passes"] for r in rows if r["category"] == cat["id"])) for _, _, rows in runs]
        out.append(f"| {cat['name']} | " + " | ".join(cells) + " |")
    out.append("")
    pairs = {}
    if args.pair:
        out.append("Paired, new minus old (95% percentile bootstrap over the specifications, seed 7, 20,000 resamples; "
                   "McNemar's exact test on the discordant pairs). Better: the interval is above zero.")
        out.append("")
        out.append("| New − old | Both pass | New only | Old only | Neither | Difference (points) | 95% interval | McNemar p | Reading |")
        out.append("|---|---|---|---|---|---|---|---|---|")
        for pr in args.pair:
            new, _, old = pr.partition(":")
            if new not in by_name or old not in by_name:
                raise SystemExit(f"--pair {pr}: name runs from --names ({', '.join(by_name)})")
            if summary[new]["missing"] or summary[old]["missing"]:
                out.append(f"| {new} − {old} | incomplete | | | | | | | |")
                continue
            d = paired_difference([r["passes"] for r in by_name[new]], [r["passes"] for r in by_name[old]])
            pairs[pr] = d
            out.append(f"| {new} − {old} | {d['both']} | {d['new_only']} | {d['old_only']} | {d['neither']} | "
                       f"{d['difference']:+.1f} | [{d['low']:+.1f}, {d['high']:+.1f}] | {d['mcnemar_p']:.3g} | {d['reading']} |")
        out.append("")
    if tool_runs:
        out += tool_use_table(tool_runs)
    for name, run, rows in runs:
        out.append(f"## {name}")
        out.append("")
        out.append(f"Model `{run.get('model')}`, guide `{run.get('docs')}`, grader `{run.get('aether_version')}` "
                   f"(sha256 {str(run.get('aether_sha256'))[:16]}).")
        out.append("")
        codes = Counter(r["code"] or ("no program" if r["no_program"] else "(no code)" if not r["runs_cleanly"] else "ran, wrong output")
                        for r in rows if not r["missing"] and not r["prints_spec"])
        out.append("Failing programs by first diagnostic: " + (", ".join(f"{c} {k}" for c, k in codes.most_common(15)) or "none") + ".")
        invented = Counter()
        for r in rows:
            m = re.search(r"identifier '([^']+)' not in scope", r.get("message") or "")
            if m:
                invented[m.group(1)] += 1
        if invented:
            out.append("")
            out.append("Names not in scope (what it reached for): " + ", ".join(f"`{k}` {v}" for k, v in invented.most_common(20)) + ".")
        out.append("")
    md = "\n".join(out) + "\n"
    if args.out_md:
        args.out_md.write_text(md, encoding="utf-8")
    if args.out_json:
        save_json(args.out_json, {"schema": FIXED_SCHEMA, "step": "report", "specs_sha256": fixed["_sha256"],
                                  "runs": {name: {"summary": summary[name], "rows": rows} for name, _, rows in runs},
                                  "pairs": pairs})
    sys.stdout.write(md)
    return 0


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
    if args.specs:
        return cmd_report_fixed(args)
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
    g.add_argument("--specs-only", action="store_true",
                   help="a spec writer: specifications only, no programs (I9-F's first step)")
    g.add_argument("--per-category", type=int, default=None, help="specifications per category (default: the category file's)")
    g.add_argument("--seed-base", type=int, default=None, help="the specification seeds' base (default: the category file's)")
    g.add_argument("--specs", type=pathlib.Path, default=None,
                   help="a frozen fixed-spec file: one program per specification, no specification step (I9-F)")
    g.add_argument("--arm", choices=sorted(ARMS), default="a0",
                   help="the tool lap (with --specs): a0 today's first attempt, a1 check_program and run_program, "
                        "a2 those and check_piece, a1-lookup those of a1 and lookup")
    g.add_argument("--tool-calls", type=int, default=TOOL_CALLS_DEFAULT,
                   help=f"tool calls allowed before the final program (every arm but a0; default {TOOL_CALLS_DEFAULT})")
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

    f = sub.add_parser("freeze", help="I9-F: the first N confirmed specifications per category, frozen to a file")
    f.add_argument("--categories", type=pathlib.Path, default=default_cats)
    f.add_argument("--run", type=pathlib.Path, action="append", required=True, help="a spec writer's --specs-only run")
    f.add_argument("--oracle", type=pathlib.Path, action="append", required=True)
    f.add_argument("--per-category", type=int, default=40)
    f.add_argument("--version", required=True, help="e.g. open-programs-fixed-20261214")
    f.add_argument("--out", type=pathlib.Path, required=True)

    r = sub.add_parser("report", help="the ladder and the side measures")
    r.add_argument("--categories", type=pathlib.Path, default=default_cats)
    r.add_argument("--run", type=pathlib.Path, action="append", required=True)
    r.add_argument("--names", nargs="*")
    r.add_argument("--oracle", type=pathlib.Path)
    r.add_argument("--corpus", type=pathlib.Path, action="append")
    r.add_argument("--out-md", type=pathlib.Path)
    r.add_argument("--out-json", type=pathlib.Path)
    r.add_argument("--specs", type=pathlib.Path, help="a fixed-spec file: report I9-F runs of it")
    r.add_argument("--pair", action="append", help="NEW:OLD, two names from --names (with --specs)")

    args = ap.parse_args(argv)
    if args.cmd == "generate":
        return cmd_generate(args)
    if args.cmd == "oracle":
        return cmd_oracle(args)
    if args.cmd == "freeze":
        return cmd_freeze(args)
    return cmd_report(args)


if __name__ == "__main__":
    sys.exit(main())
