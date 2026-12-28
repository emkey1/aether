#!/usr/bin/env python3
"""Tools for an agent writing Aether: check or run a whole program, check one piece of a program, and look up
a builtin or a topic.

The runner of roadmap item T4, as far as the tool lap needs it (docs/proposals/2026-12-28-piece-checking.md).
`check_piece` is that note's option 1 as a prototype: it needs no compiler change, because it writes a
synthetic program and compiles that with today's `--no-run --diagnostics-json`.

  - The piece is one or more declarations (`fn`, `type`, `const`), kept exactly as written at the top of the
    synthetic file, so a diagnostic's line in the piece is its line in the synthetic file.
  - The context is the rest of the program so far, or signature-only lines such as `fn weight(x: Int) -> Int`
    for functions not written yet, or both. Every function body in it, methods included, becomes a default
    return on the same lines (`{ ret 0; }`, `{ ret ""; }`, `{ ret []; }`, `{ ret new T(); }`, ...), and its
    top-level statements are blanked. Its annotations stay, so the stub of a `@pure` function is still
    `@pure`: a default return is pure, where a trapping `halt` is not.
  - A context declaration the piece redefines is dropped: the piece's version wins.
  - An empty `fn main` is added when neither declares one, so ENTRY-001 does not fire.
  - When the piece holds several functions and fails, each is also compiled alone, the others stubbed, so
    an error in one cannot hide another's (a SCOPE-001 or an FX-001 stops the compiler before its type pass).

A function whose return type has no default value (ToonDoc, ToonNode, MStream, or a type nobody declared)
keeps its body when it has one; a signature-only one is reported as unstubbable.

The stubbing is done in the source text, not on a tree, because the front end's semantic pass scans the
text as well as the AST (src/aether/semantic.c, aetherPerformSemanticAnalysis). Line structure is kept
everywhere, as the front end's own pre-passes keep it.

`lookup` answers from the docs of this checkout, with no list of its own: the generated builtin appendix of the
full guide (names, signatures, effects), the guides' tables and sentences (what a builtin does, what to write
instead of a name that is not one) and their sections (a topic). The answers fit the compiler as far as the docs
do: `tools/gen_builtin_appendix.py --check` says whether the appendix matches a build.

Command line, for an MCP server to wrap or for use by hand:

  aether_runner.py check-piece   --aether-bin BIN PIECE [--context FILE] [--json]
  aether_runner.py check-program --aether-bin BIN FILE [--json]
  aether_runner.py run-program   --aether-bin BIN FILE [--json]
  aether_runner.py lookup        QUERY [--docs-dir DIR] [--json]

Programs run under `--deny` (default `net,proc`, the benchmark's) in a fresh temporary folder, with a time
limit. Temporary paths are scrubbed from what comes back.
"""

from __future__ import annotations

import argparse
import dataclasses
import difflib
import functools
import json
import pathlib
import re
import sys
import tempfile
from typing import Any

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import aether_doc_bench as adb  # noqa: E402

TOOL_OUTPUT_LIMIT_DEFAULT = 1200
MAX_ISOLATED = 8
TEMP_PREFIX = "aether-doc-bench-"  # adb.strip_run_dirs scrubs paths under this prefix
DOCS_DIR = pathlib.Path(__file__).resolve().parents[1] / "docs"
FULL_GUIDE = "aether_for_llms_and_others.md"           # holds the generated appendix
SHORT_GUIDE = "aether_for_llms_medium_contexts.md"     # its sections are shorter: a topic is answered from it first
LOOKUP_LIMIT_DEFAULT = 2400                            # characters: two of the other tools' output fields
LOOKUP_MAX_QUERIES = 4

# --------------------------------------------------------------------------- lexing


def mask(source: str) -> str:
    """`source` with the insides of string literals and comments replaced by spaces, newlines kept, so a
    brace or a keyword inside text cannot fool a scan. Same length as `source`."""
    out = list(source)
    i, n = 0, len(source)
    while i < n:
        c = source[i]
        if c == '"':
            j = i + 1
            while j < n and source[j] not in '"\n':
                j += 2 if source[j] == "\\" and j + 1 < n and source[j + 1] != "\n" else 1
            for k in range(i + 1, min(j, n)):
                out[k] = " "
            i = j + 1
        elif source.startswith("//", i):
            j = source.find("\n", i)
            j = n if j == -1 else j
            for k in range(i, j):
                out[k] = " "
            i = j
        elif source.startswith("/*", i):
            j = source.find("*/", i + 2)
            j = n if j == -1 else j + 2
            for k in range(i, j):
                if out[k] != "\n":
                    out[k] = " "
            i = j
        else:
            i += 1
    return "".join(out)


def blank(text: str) -> str:
    """Spaces for every character but newlines: the same lines, nothing on them."""
    return "".join("\n" if c == "\n" else " " for c in text)


_OPEN = {"(": ")", "[": "]", "{": "}"}
_CLOSE = {")", "]", "}"}
_WORD_RE = re.compile(r"[A-Za-z_]\w*")


def match_close(m: str, i: int) -> int:
    """Index just past the bracket that closes the one at m[i] (any of ( [ {); len(m) when unclosed."""
    depth = 0
    for j in range(i, len(m)):
        ch = m[j]
        if ch in _OPEN:
            depth += 1
        elif ch in _CLOSE:
            depth -= 1
            if depth == 0:
                return j + 1
    return len(m)


def skip_ws(m: str, i: int, hi: int) -> int:
    while i < hi and m[i] in " \t\r\n":
        i += 1
    return i


def split_top(text: str, sep: str = ",") -> list[str]:
    """`text` split at `sep` outside brackets, empty parts dropped."""
    parts, depth, start = [], 0, 0
    for i, ch in enumerate(text):
        if ch in _OPEN:
            depth += 1
        elif ch in _CLOSE:
            depth -= 1
        elif ch == sep and depth == 0:
            parts.append(text[start:i])
            start = i + 1
    parts.append(text[start:])
    return [p.strip() for p in parts if p.strip()]


# --------------------------------------------------------------------------- declarations


@dataclasses.dataclass
class Decl:
    kind: str                                 # fn, type, mod, const, let, use, stmt
    name: str | None
    start: int                                # first character, annotations included
    end: int                                  # just past the declaration
    ret: str | None = None                    # fn: the declared return type, "" when none
    body: tuple[int, int] | None = None       # fn, type, mod: '{' to just past its '}'
    header_end: int | None = None             # fn: just past the header (its return type)
    inner: list["Decl"] = dataclasses.field(default_factory=list)  # type, mod: the declarations inside

    @property
    def signature_only(self) -> bool:
        return self.kind == "fn" and self.body is None


def _statement_end(m: str, i: int, hi: int) -> int:
    """End of a top-level statement: just past its `;` at depth 0, or past a block that closes at depth 0
    and is not followed by `else`."""
    depth = 0
    j = i
    while j < hi:
        ch = m[j]
        if ch in _OPEN:
            depth += 1
        elif ch in _CLOSE:
            depth -= 1
            if depth <= 0 and ch == "}":
                k = skip_ws(m, j + 1, hi)
                if not m.startswith("else", k):
                    return j + 1
        elif ch == ";" and depth <= 0:
            return j + 1
        j += 1
    return hi


def _parse_fn(m: str, k: int, hi: int, start: int) -> Decl:
    """A `fn` whose keyword is at m[k]."""
    i = skip_ws(m, k + 2, hi)
    w = _WORD_RE.match(m, i)
    name = w.group(0) if w else None
    i = skip_ws(m, w.end() if w else i, hi)
    if i >= hi or m[i] != "(":
        return Decl("stmt", name, start, _statement_end(m, k, hi))
    i = match_close(m, i)
    ret = ""
    header_end = i
    j = skip_ws(m, i, hi)
    if m.startswith("->", j):
        t0 = skip_ws(m, j + 2, hi)
        t, depth = t0, 0
        while t < hi:
            ch = m[t]
            if ch in "([":
                depth += 1
            elif ch in ")]":
                depth -= 1
            elif depth == 0 and ch in "{;\n":
                break
            t += 1
        ret = m[t0:t].strip()
        header_end = t0 + len(m[t0:t].rstrip())
        j = skip_ws(m, t, hi)
    if j < hi and m[j] == "{":
        b1 = match_close(m, j)
        return Decl("fn", name, start, b1, ret=ret, body=(j, b1), header_end=header_end)
    end = header_end
    e = header_end
    while e < hi and m[e] in " \t":
        e += 1
    if e < hi and m[e] == ";":
        end = e + 1
    return Decl("fn", name, start, end, ret=ret, header_end=header_end)


def scan_decls(m: str, lo: int = 0, hi: int | None = None) -> list[Decl]:
    """The declarations of masked text `m` between lo and hi, at bracket depth 0 there."""
    hi = len(m) if hi is None else hi
    decls: list[Decl] = []
    i = lo
    annotations_at: int | None = None
    while i < hi:
        i = skip_ws(m, i, hi)
        if i >= hi:
            break
        if m[i] == ";":
            decls.append(Decl("stmt", None, i, i + 1))
            i += 1
            continue
        if m[i] == "@":
            if annotations_at is None:
                annotations_at = i
            j = m.find("\n", i, hi)
            i = hi if j == -1 else j + 1
            continue
        start = annotations_at if annotations_at is not None else i
        annotations_at = None
        k = i
        w = _WORD_RE.match(m, k)
        word = w.group(0) if w else ""
        if w and word == "export":
            k = skip_ws(m, w.end(), hi)
            w = _WORD_RE.match(m, k)
            word = w.group(0) if w else ""
        if word == "fn":
            d = _parse_fn(m, k, hi, start)
        elif w and word in ("type", "mod"):
            n0 = skip_ws(m, w.end(), hi)
            nw = _WORD_RE.match(m, n0)
            b0 = m.find("{", n0, hi)
            if not nw or b0 == -1:
                d = Decl("stmt", None, start, _statement_end(m, k, hi))
            else:
                b1 = match_close(m, b0)
                d = Decl(word, nw.group(0), start, b1, body=(b0, b1))
                d.inner = scan_decls(m, b0 + 1, b1 - 1)
        elif w and word in ("const", "let", "use"):
            n0 = skip_ws(m, w.end(), hi)
            nw = _WORD_RE.match(m, n0)
            name = nw.group(0) if nw and word != "use" else None
            d = Decl(word, name, start, _statement_end(m, k, hi))
        else:
            d = Decl("stmt", None, start, _statement_end(m, k, hi))
        decls.append(d)
        i = max(d.end, i + 1)
    return decls


# --------------------------------------------------------------------------- stubs

SCALAR_DEFAULTS = {"Int": "0", "Real": "0.0", "Float": "0.0", "Text": '""', "String": '""', "Bool": "false"}


def default_value(ret: str, records: set[str]) -> str | None:
    """The value a stub returns for type `ret`: "" for Void (a bare `ret;`), None when there is none."""
    t = (ret or "").strip()
    if t in ("", "Void"):
        return ""
    if t in SCALAR_DEFAULTS:
        return SCALAR_DEFAULTS[t]
    if t.endswith("[]"):
        return "[]"
    if t.startswith("Map[") and t.endswith("]"):
        return "{}"
    if t.startswith("(") and t.endswith(")"):
        vals = [default_value(p, records) for p in split_top(t[1:-1])]
        if not vals or any(not v for v in vals):
            return None
        return "(" + ", ".join(vals) + ")"
    if t in records:
        return f"new {t}()"
    return None


def stub_text(value: str) -> str:
    return "{ ret; }" if value == "" else f"{{ ret {value}; }}"


@dataclasses.dataclass
class Stubbed:
    text: str
    stubbed: list[str]
    unstubbable: list[str]
    has_main: bool


def _fn_edits(src: str, d: Decl, records: set[str], label: str, stubbed: list[str],
              unstubbable: list[str]) -> list[tuple[int, int, str]]:
    value = default_value(d.ret or "", records)
    if value is None:
        if d.signature_only:
            # Kept as a bare signature, which today's compiler accepts as long as no `;` follows it.
            unstubbable.append(f"{label} -> {d.ret}")
            return [(d.header_end, d.end, "")]
        return []  # a body with no default to stand for it stays as written
    stubbed.append(label)
    if d.body:
        b0, b1 = d.body
        return [(b0, b1, stub_text(value) + "\n" * src.count("\n", b0, b1))]
    # signature-only: the stub goes after the header, in place of any trailing `;` (never a newline)
    return [(d.header_end, d.end, " " + stub_text(value))]


def stub_source(src: str, drop: set[str], records: set[str], keep_main: bool = True) -> Stubbed:
    """`src` with every function body stubbed (methods and module functions too), its top-level statements
    blanked, and the declarations named in `drop` blanked. Line structure kept."""
    m = mask(src)
    edits: list[tuple[int, int, str]] = []
    stubbed: list[str] = []
    unstubbable: list[str] = []
    has_main = False
    for d in scan_decls(m):
        if d.kind == "stmt" or (d.name in drop and d.kind in ("fn", "type", "mod", "const", "let")):
            edits.append((d.start, d.end, blank(src[d.start:d.end])))
            continue
        if d.kind == "fn":
            if d.name == "main":
                if not keep_main:
                    edits.append((d.start, d.end, blank(src[d.start:d.end])))
                    continue
                has_main = True
            edits.extend(_fn_edits(src, d, records, d.name or "?", stubbed, unstubbable))
        elif d.kind in ("type", "mod"):
            for inner in d.inner:
                if inner.kind == "fn":
                    edits.extend(_fn_edits(src, inner, records, f"{d.name}.{inner.name}", stubbed, unstubbable))
    out = src
    for a, b, rep in sorted(edits, key=lambda e: e[0], reverse=True):
        out = out[:a] + rep + out[b:]
    return Stubbed(out, stubbed, unstubbable, has_main)


def stub_named(src: str, names: set[str], records: set[str]) -> str:
    """`src` with the bodies of the top-level functions named in `names` stubbed, nothing else touched."""
    m = mask(src)
    edits: list[tuple[int, int, str]] = []
    for d in scan_decls(m):
        if d.kind == "fn" and d.name in names:
            edits.extend(_fn_edits(src, d, records, d.name, [], []))
    for a, b, rep in sorted(edits, key=lambda e: e[0], reverse=True):
        src = src[:a] + rep + src[b:]
    return src


def declared_types(*sources: str) -> set[str]:
    names: set[str] = set()
    for s in sources:
        for d in scan_decls(mask(s)):
            if d.kind == "type" and d.name:
                names.add(d.name)
    return names


# --------------------------------------------------------------------------- running the compiler


def _scrub(text: Any) -> Any:
    return adb.strip_run_dirs(text) if isinstance(text, str) else text


def compile_only(source: str, aether_bin: pathlib.Path, flags: list[str], timeout: float,
                 name: str = "program.aether") -> dict[str, Any]:
    """`aether --no-cache --no-run --diagnostics-json` on `source`: {ok, diagnostics, stderr, timed_out}."""
    with tempfile.TemporaryDirectory(prefix=TEMP_PREFIX) as tmp:
        path = pathlib.Path(tmp) / name
        path.write_text(source, encoding="utf-8")
        run = adb.run_captured([str(aether_bin), *flags, "--no-cache", "--no-run", "--diagnostics-json", str(path)],
                               cwd=pathlib.Path(tmp), timeout=timeout)
    stderr = _scrub(run["stderr"] or "")
    diagnostics: list[dict[str, Any]] = []
    text = stderr.strip()
    if text.startswith("["):
        try:
            parsed, _ = json.JSONDecoder().raw_decode(text)  # the compiler's one array; anything after it is ignored
            if isinstance(parsed, list):
                diagnostics = [adb._strip_run_dirs_in_diagnostics(d) for d in parsed if isinstance(d, dict)]
        except json.JSONDecodeError:
            pass
    ok = run["returncode"] == 0 and not run["timed_out"]
    return {"ok": ok, "diagnostics": diagnostics, "stderr": stderr, "timed_out": bool(run["timed_out"]),
            "returncode": run["returncode"]}


def _errors(diags: list[dict[str, Any]]) -> list[dict[str, Any]]:
    return [d for d in diags if (d.get("severity") or "error") == "error"]


def _render_diag(d: dict[str, Any], where: str) -> str:
    code = d.get("code")
    msg = (d.get("message") or "").strip()
    line = f"{where}: [{code}] {msg}" if code else f"{where}: {msg}"
    hint = (d.get("hint") or "").strip()
    if hint:
        line += "\n  hint: " + hint[:300]
    return line


def _plural(n: int, word: str) -> str:
    return f"{n} {word}" + ("" if n == 1 else "s")


# --------------------------------------------------------------------------- the tools


def check_program(source: str, aether_bin: pathlib.Path, flags: list[str], timeout: float,
                  limit: int = TOOL_OUTPUT_LIMIT_DEFAULT) -> dict[str, Any]:
    """Compile a whole program without running it."""
    r = compile_only(source, aether_bin, flags, timeout)
    errs = _errors(r["diagnostics"])
    if r["ok"]:
        text = "check_program: compiles"
    elif r["timed_out"]:
        text = "check_program: the compiler timed out"
    elif errs:
        text = f"check_program: {_plural(len(errs), 'error')}\n" + "\n".join(
            _render_diag(d, f"line {d.get('line')}") for d in errs)
    else:
        text = "check_program: does not compile\n" + (r["stderr"] or "").strip()
    return {"text": adb.truncate_for_prompt(text, limit),
            "meta": {"ok": r["ok"], "codes": [d.get("code") for d in errs]}}


def run_program(source: str, aether_bin: pathlib.Path, flags: list[str], timeout: float,
                limit: int = TOOL_OUTPUT_LIMIT_DEFAULT) -> dict[str, Any]:
    """Compile and run a whole program, as the grader will."""
    with tempfile.TemporaryDirectory(prefix=TEMP_PREFIX) as tmp:
        path = pathlib.Path(tmp) / "program.aether"
        path.write_text(source, encoding="utf-8")
        run = adb.run_captured([str(aether_bin), *flags, "--no-cache", str(path)], cwd=pathlib.Path(tmp),
                               timeout=timeout)
    stdout = run["stdout"] or ""
    stderr = _scrub(run["stderr"] or "")
    head = (f"run_program: killed after {timeout:g} s (time limit)" if run["timed_out"]
            else f"run_program: exit status {run['returncode']}")
    text = (head + "\nstdout:\n" + adb.truncate_for_prompt(stdout, limit)
            + "\nstderr:\n" + adb.truncate_for_prompt(stderr, limit))
    return {"text": text, "meta": {"returncode": run["returncode"], "timed_out": bool(run["timed_out"])}}


# A name the compiler knows nothing about: the plain message, with nothing after it (a field, a method or a near
# miss gets an explanation or a hint, and is not a function still to write).
_SCOPE_RE = re.compile(r"^(?:Aether scope error: )?identifier '([^']+)' not in scope\.?$")


def _call_arity(masked_piece: str, name: str) -> int | None:
    m = re.search(rf"\b{re.escape(name)}\s*\(", masked_piece)
    if not m:
        return None
    open_at = m.end() - 1
    return len(split_top(masked_piece[open_at + 1:match_close(masked_piece, open_at) - 1]))


def check_piece(piece: str, context: str, aether_bin: pathlib.Path, flags: list[str], timeout: float,
                limit: int = TOOL_OUTPUT_LIMIT_DEFAULT) -> dict[str, Any]:
    """Check `piece` against `context` (see the module doc). Returns {"text": for the model, "meta": ...}."""
    piece_text = piece.rstrip("\n") + "\n"
    context = context or ""
    pm = mask(piece_text)
    pdecls = scan_decls(pm)
    piece_names = {d.name for d in pdecls if d.name and d.kind in ("fn", "type", "mod", "const", "let")}
    piece_has_main = any(d.kind == "fn" and d.name == "main" for d in pdecls)
    piece_has_stmt = any(d.kind == "stmt" for d in pdecls)
    records = declared_types(piece_text, context)
    ctx = stub_source(context, drop=piece_names, records=records, keep_main=not piece_has_stmt)
    p_lines = piece_text.count("\n")
    ctx_text = ctx.text.rstrip("\n") + "\n" if ctx.text.strip() else ""
    c_lines = ctx_text.count("\n")
    add_main = not (piece_has_main or piece_has_stmt or ctx.has_main)
    tail = "fn main() -> Void { ret; }\n" if add_main else ""

    def synthetic(piece_src: str) -> str:
        return piece_src + "\n" + ctx_text + tail

    def where(line: Any) -> str:
        if not isinstance(line, int):
            return "piece"
        if line <= p_lines:
            return f"piece line {line}"
        if line <= p_lines + 1 + c_lines:
            return f"context line {line - p_lines - 1}"
        return "the added main"

    whole = compile_only(synthetic(piece_text), aether_bin, flags, timeout, name="piece.aether")
    errs = _errors(whole["diagnostics"])
    seen = {(d.get("line"), d.get("code"), d.get("message")) for d in errs}
    isolated: list[dict[str, Any]] = []
    piece_fns = [d for d in pdecls if d.kind == "fn" and d.name and d.name != "main" and d.body]
    if not whole["ok"] and not whole["timed_out"] and len(piece_fns) > 1:
        for d in piece_fns[:MAX_ISOLATED]:
            alone = stub_named(piece_text, {o.name for o in piece_fns if o is not d}, records)
            r = compile_only(synthetic(alone), aether_bin, flags, timeout, name="piece.aether")
            lo, hi = piece_text.count("\n", 0, d.start) + 1, piece_text.count("\n", 0, d.end) + 1
            new = [e for e in _errors(r["diagnostics"])
                   if (e.get("line"), e.get("code"), e.get("message")) not in seen
                   and isinstance(e.get("line"), int) and lo <= e["line"] <= hi]
            for e in new:
                seen.add((e.get("line"), e.get("code"), e.get("message")))
            if new:
                isolated.append({"fn": d.name, "diagnostics": new})
    undeclared: list[dict[str, Any]] = []
    for e in errs + [x for i in isolated for x in i["diagnostics"]]:
        mm = _SCOPE_RE.match((e.get("message") or "").strip())
        hint = (e.get("hint") or "").strip()
        if not mm or (hint and not re.fullmatch(r"see SCOPE-001 in the Aether guide\.?", hint)):
            continue
        arity = _call_arity(pm, mm.group(1))
        if arity is not None and mm.group(1) not in {u["name"] for u in undeclared}:  # called: a function to write
            undeclared.append({"name": mm.group(1), "arity": arity})

    n_err = len(errs) + sum(len(i["diagnostics"]) for i in isolated)
    if whole["ok"]:
        lines = ["check_piece: compiles"]
    elif whole["timed_out"]:
        lines = ["check_piece: the compiler timed out"]
    else:
        lines = [f"check_piece: {_plural(n_err, 'error')}" if n_err else "check_piece: does not compile"]
        lines.extend(_render_diag(e, where(e.get("line"))) for e in errs)
        for i in isolated:
            lines.extend(_render_diag(e, where(e.get("line")) + f" (fn {i['fn']} checked alone)")
                         for e in i["diagnostics"])
        if not n_err:
            lines.append((whole["stderr"] or "").strip())
    for u in undeclared:
        called = f", called with {_plural(u['arity'], 'argument')}" if u["arity"] is not None else ""
        lines.append(f"not in scope: {u['name']}{called}. No builtin has that name; if it is a function you will "
                     f"write, put its signature after CONTEXT:, such as `fn {u['name']}(...) -> Int`.")
    if ctx.unstubbable:
        lines.append("no stub for these (give their bodies in the context): " + ", ".join(ctx.unstubbable))
    if ctx.stubbed:
        lines.append("stubbed from the context: " + ", ".join(ctx.stubbed))
    meta = {"ok": whole["ok"], "codes": [e.get("code") for e in errs],
            "isolated_codes": [e.get("code") for i in isolated for e in i["diagnostics"]],
            "stubbed": ctx.stubbed, "unstubbable": ctx.unstubbable, "undeclared": undeclared,
            "added_main": add_main, "piece_lines": p_lines, "context_lines": c_lines}
    return {"text": adb.truncate_for_prompt("\n".join(lines), limit), "meta": meta}


# --------------------------------------------------------------------------- lookup: the guides, indexed

_APPENDIX_RE = re.compile(r"<!-- BEGIN GENERATED BUILTIN INVENTORY -->(.*?)<!-- END GENERATED BUILTIN INVENTORY -->", re.S)
_SPAN_RE = re.compile(r"`([^`]+)`")
_LEAD_RE = re.compile(r"([A-Za-z_]\w*)\s*(\(|$)")
_CODE_RE = re.compile(r"[A-Z]+-(?:[A-Z]+-)*[A-Z0-9]+")
# Rule lists: they name builtins in passing, so they say what to write instead of a name, not what a builtin does.
_RULE_SECTIONS = ("Rule labels", "Highest-Value Rules", "Never Generate", "Repair rules", "Removed spellings",
                  "Validation")
_STOP_WORDS = {"a", "an", "and", "the", "of", "to", "in", "on", "for", "with", "how", "do", "i", "is", "are", "what",
               "aether", "builtin", "builtins", "function", "functions", "guide", "section", "topic", "about", "use"}


@dataclasses.dataclass
class Builtin:
    name: str
    signature: str | None   # as the appendix or the guide's tables write it; None: only the name is documented
    fx: bool
    about: str = ""         # one line on what it does, "" when the guide has none


@dataclasses.dataclass
class Unit:
    """One statement of a guide: a table row, a sentence or a line of code."""
    kind: str               # row, sentence, code
    text: str
    section: str
    cells: tuple[str, ...] = ()
    full: bool = True       # from the full guide, else from the short one


@dataclasses.dataclass
class Section:
    heading: str
    text: str
    words: set[str]         # the heading's words, stemmed


@dataclasses.dataclass
class Reference:
    builtins: dict[str, Builtin]
    units: list[Unit]
    sections: list[Section]  # the short guide's, then the full guide's
    topics: list[str]        # the short guide's headings, for an answer that found nothing


def _stem(word: str) -> str:
    w = word.lower()
    if len(w) > 3 and w.endswith("s") and not w.endswith("ss"):
        w = w[:-1]
    for suffix in ("ing", "ed"):
        if w.endswith(suffix) and len(w) - len(suffix) >= 4:
            w = w[:-len(suffix)]
    return w[:-1] if len(w) > 4 and w.endswith("e") else w


def _words(text: str) -> list[str]:
    """The words of a name or a phrase, in lower case: `fileExists`, `file_exists` and "file exists" have the same."""
    return [w.lower() for w in re.findall(r"[A-Z]+(?![a-z])|[A-Z]?[a-z]+|\d+", text)]


def _stems(text: str) -> set[str]:
    words = _words(text)
    return {_stem(w) for w in words if w not in _STOP_WORDS} or {_stem(w) for w in words}


def _cells(row: str) -> tuple[str, ...]:
    """A table row's cells; a `|` inside a code span does not split."""
    masked = _SPAN_RE.sub(lambda m: "`" + "x" * len(m.group(1)) + "`", row.replace("\\|", "xx"))
    cuts = [i for i, c in enumerate(masked) if c == "|"]
    return tuple(row[a + 1:b].strip().replace("\\|", "|") for a, b in zip(cuts, cuts[1:]))


def _sentences(text: str) -> list[str]:
    return [s for s in re.split(r"(?<=[.])\s+(?=[A-Z`*(])", text) if s]


def _read_guide(text: str) -> tuple[list[Section], list[Unit]]:
    """A guide's `##` and `###` sections, and its table rows, sentences and code lines."""
    sections: list[Section] = []
    units: list[Unit] = []
    heading, body, prose, fenced = "", [], [], False

    def end_prose() -> None:
        if prose:
            joined = re.sub(r"^(?:[-*]|\d+\.)\s+", "", " ".join(prose))
            units.extend(Unit("sentence", s, heading) for s in _sentences(joined))
            prose.clear()

    def end_section() -> None:
        end_prose()
        content = "\n".join(body).strip("\n")
        if heading and content.strip("- \n") and not heading.startswith("Aether for LLMs"):  # not the title
            title = re.sub(r"\([A-Z0-9, -]+\)|\s—.*", "", heading)
            sections.append(Section(heading, content, _stems(title)))
        body.clear()

    for line in text.split("\n"):
        bare = line.strip()
        if bare.startswith("```"):
            end_prose()
            fenced = not fenced
        elif fenced:
            units.append(Unit("code", bare, heading))
        elif re.match(r"#{1,3} ", line):
            end_section()
            heading = line.lstrip("# ").strip()
            continue
        elif bare.startswith("|"):
            end_prose()
            if not re.fullmatch(r"[|\s:-]+", bare):
                units.append(Unit("row", bare, heading, _cells(bare)))
        elif not bare:
            end_prose()
        else:
            if re.match(r"(?:[-*]|\d+\.)\s", bare):
                end_prose()
            prose.append(bare)
        body.append(line)
    end_section()
    return sections, units


def _one_line(text: str, limit: int = 240) -> str:
    t = " ".join(text.split())
    return t if len(t) <= limit else t[:limit].rsplit(" ", 1)[0].rstrip(",;:") + " ..."


def _called(text: str, name: str) -> str | None:
    """The code span in `text` that is a call of `name` with its parameters, such as `round(x) -> Int`; an example
    call, such as `parse_int("42")`, is not one."""
    for span in _SPAN_RE.findall(text):
        if re.fullmatch(rf"{re.escape(name)}\((?![\"'\[\d-]).*\)(?: -> .+)?", span):
            return span
    return None


def _describe(name: str, units: list[Unit], typed: bool) -> tuple[str | None, str]:
    """(the call as the guide writes it, what the guide says it does) for a builtin: from the table row that is
    its own, else from the row it shares with others and the statement that is about it. When its types are not
    known otherwise (`typed` false), a shared table's `Unless noted, ...` rule is added."""
    units = [u for u in units if u.kind != "code" and not u.section.startswith(_RULE_SECTIONS)]
    rows = [u for u in units if u.kind == "row"]
    for u in rows:
        call = _called(u.cells[0], name)
        if call:
            about = "; ".join(c for c in u.cells[1:] if c and not re.match(r"(?:yes|no)\b", c))
            about = re.sub(r"^`\([^`]*\) -> [^`]+`\s*(?:[—;]\s*)?", "", about)  # its type: the signature has it
            return call, "" if re.fullmatch(r"`[A-Z]\w*`", about) else about
    call, label, rule = None, "", ""
    for u in rows:
        for cell in u.cells[1:]:
            hit = _called(cell, name)
            before, _, after = cell.partition(f"`{hit}`")
            if hit and not re.search(r"\w", re.sub(r"\([^)]*\)", "", _SPAN_RE.sub("", before))):  # a list of calls
                alone = not before and not re.search(r"`\w+\(", re.sub(rf"`{name}\(", "", after))
                note = re.match(r".*" if alone else r"\s*\([^)]*\)", after)
                call, label = hit, u.cells[0] + (note.group(0) if note else "")
                rule = next((v.text for v in units if v.section == u.section and v.text.startswith("Unless noted")), "")
                break
        if call:
            break
    calls = [c for c in (_called(u.text, name) for u in units) if c]
    call = call or next((c for c in calls if re.match(r"\w+\([\w, ]*\)", c)), None)
    near = 50 if label else 90      # how far into a sentence the name may come for the sentence to be about it
    said = [(min(at), c) for u in units if u.kind == "sentence" for c in re.split(r";\s+(?=`)", u.text)
            if len(_SPAN_RE.sub("", c)) > 12
            and (at := [i for i in (c.find(f"`{name}`"), c.find(f"`{call}`")) if -1 < i < near])]
    sentence = min(said, key=lambda t: t[0])[1] if said else ""
    if typed or "->" in (call or "") or "`Int`" in sentence:
        rule = ""
    about = ". ".join(t.rstrip(".") for t in (label, sentence, rule) if t)
    return call, about or next((" | ".join(u.cells) for u in rows if f"`{name}`" in u.text), "")


def _read_appendix(text: str, units: list[Unit], more: list[Unit]) -> dict[str, Builtin]:
    """Every builtin of the generated appendix, described from the full guide's units, else from `more`."""
    m = _APPENDIX_RE.search(text)
    if not m:
        raise ValueError(f"no generated builtin inventory in {FULL_GUIDE}")
    out: dict[str, Builtin] = {}
    tier = ""
    for line in m.group(1).split("\n"):
        if line.startswith("### "):
            tier = line[4:]
        elif tier == "Documented signatures" and line.startswith("| `"):
            signature, effect = _cells(line)
            name = signature[1:].split("(", 1)[0]
            out[name] = Builtin(name, signature.strip("`"), "fx" in effect, _describe(name, units, True)[1])
        elif tier and line.startswith("**"):
            for name, fx in re.findall(r"`([^`]+)`( \*fx\*)?", line):
                call, about = None, ""
                if tier.startswith("Documented earlier"):
                    call, about = _describe(name, units, False)
                    if not (call or about):
                        call, about = _describe(name, more, False)
                out[name] = Builtin(name, call or (f"{name}(...)" if about else None), bool(fx), about)
    return out


@functools.lru_cache(maxsize=4)
def load_reference(docs_dir: pathlib.Path = DOCS_DIR) -> Reference:
    full = (docs_dir / FULL_GUIDE).read_text(encoding="utf-8")
    short = (docs_dir / SHORT_GUIDE).read_text(encoding="utf-8")
    full_sections, units = _read_guide(_APPENDIX_RE.sub("", full))
    short_sections, short_units = _read_guide(short)
    for u in short_units:
        u.full = False
    topics = [s.heading for s in short_sections if not s.heading.startswith(_RULE_SECTIONS)]
    return Reference(_read_appendix(full, units, short_units), units + short_units, short_sections + full_sections, topics)


def lookup_sha256(docs_dir: pathlib.Path = DOCS_DIR) -> str:
    """The sha256 of what lookup answers from, for a run's header."""
    return adb.sha256_text("".join((docs_dir / g).read_text(encoding="utf-8") for g in (SHORT_GUIDE, FULL_GUIDE)))


# --------------------------------------------------------------------------- lookup: the answers


def _entry(b: Builtin, short: bool = False) -> str:
    fx = "" if not b.fx else " (effectful)" if short or b.signature is None else " (effectful: call it inside `fx { }`)"
    if b.signature is None:
        return f"`{b.name}`{fx} is a builtin, but its signature is not documented: use a documented one instead"
    return f"`{b.signature}`{fx}" + (f": {_one_line(b.about, 100 if short else 240)}" if b.about else "")


def _near_builtins(name: str, ref: Reference, most: int = 6) -> list[Builtin]:
    """The documented builtins closest to `name`, by shared words, their places and the spelling; only the ones
    with exactly its words when there are any (`file_rename`, `fileExists`)."""
    words = [_stem(w) for w in _words(name)]
    flat = "".join(_words(name))

    def alike(a: str, b: str) -> bool:
        return a == b or (min(len(a), len(b)) > 3 and (a in b or b in a))

    scored, same = [], []
    for b in ref.builtins.values():
        own = [_stem(w) for w in _words(b.name)]
        if b.signature is None:
            continue
        if set(own) == set(words) or flat == "".join(_words(b.name)):
            same.append(b)
        shared = 2 * sum(any(alike(w, o) for o in own) for w in words) / (len(words) + len(own)) if words else 0.0
        placed = 0.25 if len(own) == len(words) > 1 and any(map(alike, own, words)) else 0.0
        spelled = difflib.SequenceMatcher(None, flat, "".join(_words(b.name))).ratio() if len(flat) > 2 else 0.0
        if shared >= 0.5 or spelled >= 0.75:
            scored.append((-(shared + placed + spelled), b.name))
    return same or [ref.builtins[n] for _, n in sorted(scored)[:most]]


def _mentions(name: str, ref: Reference, most: int = 2) -> list[str]:
    """What the guides say to write for a name that is not a builtin, or on a phrase: the removed spellings' row,
    else a statement with the name as code. When only the rule lists have one, or none does: also one that opens
    with it as a word, or a declaration of it in the guides' code."""
    def shown(units: list[Unit]) -> list[str]:
        units = [u for u in units if u.full == units[0].full]  # one guide's words for it: the full guide's come first
        texts = (" | ".join(c for c in u.cells if c) if u.cells else u.text for u in units)
        return list(dict.fromkeys(f"under {u.section}: " + (f"`{t}`" if u.kind == "code" else _one_line(t, 320))
                                  for u, t in zip(units, texts)))

    removed = [u for u in ref.units if u.section == "Removed spellings" and u.kind == "row"
               and re.search(rf"\b{re.escape(name)}\b", u.cells[0])]
    if removed:
        return [f"under {u.section}: {_one_line(u.cells[0], 200)}: not Aether; write {_one_line(u.cells[1], 200)}"
                for u in removed[:most]]
    as_code = re.compile(rf"(?:\w+\.|@)?{re.escape(name)}\s*(?:\(|$)")
    as_word = re.compile(rf"(?<![\w-]){re.escape(name)}(?![\w-])", re.I)
    declared = re.compile(rf"(?:let|const|fn)\s+{re.escape(name)}\b", re.I)
    coded = [u for u in ref.units if u.kind != "code" and any(map(as_code.match, _SPAN_RE.findall(u.text)))]
    if any(not u.section.startswith(_RULE_SECTIONS) for u in coded):
        return shown(coded)[:most]
    worded = [u for u in ref.units if not u.section.startswith(_RULE_SECTIONS)
              and (declared.match(u.text) if u.kind == "code" else
                   as_word.search(u.text if " " in name else u.text[:30]))]
    if coded and worded:
        return shown(coded)[:most - 1] + shown(worded)[:1]
    return shown(coded or worded)[:most]


def _topic(query: str, ref: Reference, least: float) -> tuple[Section, list[str]] | None:
    """The section whose heading best covers the query's words, and the other headings that cover them as well."""
    q = _stems(query)
    if not q:
        return None
    ranked = sorted(((len(q & s.words) / len(q), len(q & s.words) / len(s.words), s) for s in ref.sections if s.words),
                    key=lambda r: r[:2], reverse=True)  # a stable sort: the short guide first
    if not ranked or ranked[0][0] < least:
        return None
    best = ranked[0][2]
    others = dict.fromkeys(s.heading for cover, _, s in ranked if cover == ranked[0][0] and s.words != best.words)
    return best, list(others)[:4]


def _cut_section(text: str, limit: int) -> str:
    if len(text) <= limit:
        return text
    kept = text[:limit].rsplit("\n", 1)[0].rstrip()
    if sum(ln.strip().startswith("```") for ln in kept.split("\n")) % 2:
        kept += "\n```"
    return kept + "\n[cut here; look up a builtin by its name for its signature]"


def _split_queries(query: str) -> list[str]:
    """The names or topics in a request: its first paragraph, one per line or comma, without the quotes, brackets
    or labels around them. A line of code or a long sentence is neither."""
    lines = [ln.strip() for ln in query.strip().split("\n") if not ln.strip().startswith("```")]
    paragraph = "\n".join(lines).strip().split("\n\n", 1)[0]
    out = []
    for part in (p for ln in paragraph.split("\n") for p in split_top(re.sub(r"^[({](.*)[)}]$", r"\1", ln))):
        p = re.sub(r"^[\s\"'`*-]*(?:\d+[.)]\s|(?:name|topic|query)[\"'`*]*\s*[:=])", "", part, flags=re.I).strip(" \t`*'\"-.;")
        if p and len(p) <= 80 and not re.search(r"[{};=]", p):
            out.append(p)
    return list(dict.fromkeys(out))


def _answer(query: str, ref: Reference, limit: int) -> tuple[str, str]:
    """(how it was answered, the text) for one name or topic."""
    if _CODE_RE.fullmatch(query):
        rule = re.compile(rf"\s*[-*]\s+\*\*\[{re.escape(query)}\]")
        for s in ref.sections:
            lines = s.text.split("\n")
            for i, ln in enumerate(lines):
                if rule.match(ln):
                    end = next((j for j in range(i + 1, len(lines)) if re.match(r"\S", lines[j])), len(lines))
                    return "code", _cut_section("\n".join(lines[i:end]).strip(), limit)
    call = re.fullmatch(r"@?([A-Za-z_][\w.]*)\s*(?:\(.*\))?(?:\s*->.*)?", query, re.S)
    name = call.group(1).rstrip(".").rsplit(".", 1)[-1] if call else ""
    exact = ref.builtins.get(name)
    if exact and exact.signature:
        return "builtin", _entry(exact)
    named = [w for w in dict.fromkeys(re.findall(r"\w+", query)) if not name and "_" in w and w in ref.builtins]
    if named:  # a phrase about builtins it names
        return "builtin", "\n".join(_entry(ref.builtins[w]) for w in named[:4])
    head = "" if not name else f"{_entry(exact)}\n" if exact else f"there is no builtin `{name}`.\n"
    mentions = _mentions(name or query, ref)
    section = None if any("not Aether; write" in t for t in mentions) else _topic(query, ref, 1.0)
    if not section and not name and not mentions:
        section = _topic(query, ref, 0.5)
    if section:
        best, others = section
        more = f"\n[other sections: {'; '.join(others)}]" if others else ""
        return "topic", f"{best.heading}\n{_cut_section(best.text, limit - len(more) - len(best.heading))}{more}"
    near = _near_builtins(name or query, ref)
    if any(_stems(name) == _stems(b.name) for b in near):
        mentions = []  # the same words in another order or spelling: that builtin is the answer
    lines = ["The guide, " + t for t in mentions]
    if near:
        lines += ["Closest builtins:"] + ["- " + _entry(b, short=True) for b in near]
    word = re.compile(rf"\b{re.escape(name or query)}\b", re.I)
    uses = sorted(((len(word.findall(s.text)), s.heading) for s in ref.sections
                   if not s.heading.startswith(_RULE_SECTIONS)), key=lambda t: -t[0])
    uses = list(dict.fromkeys(h for n, h in uses if n > 2))[:2]
    if uses:
        lines.append(f"[sections that use the word: {'; '.join(uses)}]")
    if lines:
        return "near", head + "\n".join(lines)
    if exact:
        return "builtin", head.rstrip()
    return "none", ("no builtin has that name, and the guide has no section on it. Its sections: "
                    + "; ".join(ref.topics))


def lookup(query: str, docs_dir: pathlib.Path = DOCS_DIR, limit: int = LOOKUP_LIMIT_DEFAULT) -> dict[str, Any]:
    """What the guides say about a builtin's name, a near miss, a diagnostic code or a topic."""
    ref = load_reference(docs_dir)
    parts = _split_queries(query)
    if not parts:
        text = "lookup: give the name of a builtin or a topic, such as `split` or `maps`"
        return {"text": text, "meta": {"ok": False, "answers": []}}
    kept = parts[:LOOKUP_MAX_QUERIES]
    answers = [_answer(p, ref, limit // len(kept)) for p in kept]
    texts = [f"lookup {_one_line(p, 60)}: {text}" for p, (_, text) in zip(kept, answers)]
    if len(parts) > len(kept):
        texts.append(f"[only the first {len(kept)} are answered: ask for the others in another call]")
    return {"text": adb.truncate_for_prompt("\n\n".join(texts), limit + 400),
            "meta": {"ok": any(how != "none" for how, _ in answers),
                     "answers": [{"query": p, "how": how} for p, (how, _) in zip(kept, answers)]}}


TOOL_NAMES = ("check_program", "run_program", "check_piece", "lookup")


def run_tool(name: str, request: dict[str, str], aether_bin: pathlib.Path, flags: list[str], timeout: float,
             limit: int = TOOL_OUTPUT_LIMIT_DEFAULT) -> dict[str, Any]:
    if name == "check_program":
        return check_program(request["program"], aether_bin, flags, timeout, limit)
    if name == "run_program":
        return run_program(request["program"], aether_bin, flags, timeout, limit)
    if name == "check_piece":
        return check_piece(request["piece"], request.get("context", ""), aether_bin, flags, timeout, limit)
    if name == "lookup":
        return lookup(request["query"])
    raise ValueError(f"unknown tool {name!r}")


# --------------------------------------------------------------------------- command line


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("tool", choices=["check-piece", "check-program", "run-program", "lookup"])
    ap.add_argument("input", help="the file with the piece or the whole program; lookup: a builtin's name or a topic")
    ap.add_argument("--context", type=pathlib.Path, help="check-piece: the context file")
    ap.add_argument("--docs-dir", type=pathlib.Path, default=DOCS_DIR, help="lookup: the folder with the guides")
    ap.add_argument("--aether-bin", type=pathlib.Path, help="the compiler (every tool but lookup needs it)")
    ap.add_argument("--deny", default="net,proc", help='effect classes refused (default "net,proc"; "" for none)')
    ap.add_argument("--timeout-seconds", type=float, default=20)
    ap.add_argument("--limit", type=int, default=TOOL_OUTPUT_LIMIT_DEFAULT, help="characters per output field")
    ap.add_argument("--json", action="store_true", help="print {text, meta} as JSON")
    args = ap.parse_args(argv)
    if args.tool == "lookup":
        result = lookup(args.input, args.docs_dir)
        print(json.dumps(result, indent=2) if args.json else result["text"])
        return 0 if result["meta"]["ok"] else 1
    if not args.aether_bin:
        ap.error(f"{args.tool} needs --aether-bin")
    flags = ["--deny", args.deny] if args.deny else []
    src = pathlib.Path(args.input).read_text(encoding="utf-8")
    if args.tool == "check-piece":
        ctx = args.context.read_text(encoding="utf-8") if args.context else ""
        result = check_piece(src, ctx, args.aether_bin, flags, args.timeout_seconds, args.limit)
        ok = result["meta"]["ok"]
    elif args.tool == "check-program":
        result = check_program(src, args.aether_bin, flags, args.timeout_seconds, args.limit)
        ok = result["meta"]["ok"]
    else:
        result = run_program(src, args.aether_bin, flags, args.timeout_seconds, args.limit)
        ok = result["meta"]["returncode"] == 0 and not result["meta"]["timed_out"]
    print(json.dumps(result, indent=2) if args.json else result["text"])
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
