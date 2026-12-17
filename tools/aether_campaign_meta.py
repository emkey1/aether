#!/usr/bin/env python3
"""Metamorphic variants of an Aether program: rewrites that must not change its output.

Each transform works on tokens, so text inside string literals and comments is
never rewritten. A transform that does not apply to a program returns it
unchanged, and the runner skips it.

  rename    every let, const, parameter, loop variable and free function gets a
            suffix (fields, types, methods and `main` keep their names: field
            names reach run time through sorted_by and toon_encode)
  synonyms  the documented synonyms: and/or/not, Float/String, len, for/while,
            let mut, xor
  comments  a comment line between every two lines and a trailing comment on code
  reindent  every line's indentation removed, then re-added with tabs
  reorder   top-level fn and type declarations in reverse order (use, const and
            let stay where they are), one blank line between them
  glue      each top-level declaration starts on the line where the previous
            one closed (`} fn next() ...`): the grammar is free-form
  par       `par { ... }` becomes a plain block and `par i in` a `loop i in`
  wrap      a line break after every comma inside `( )` and `[ ]`
  flatten   the whole program on one line (line comments dropped)
  parens    the value of a `let`, an assignment and a `ret` in parentheses
  squeeze   no space beside `( ) [ ] { } , ;`
  crlf      CRLF line endings
"""
import re

TRANSFORMS = ["rename", "synonyms", "comments", "reindent", "reorder", "glue", "par",
              "wrap", "flatten", "parens", "squeeze", "crlf"]

KEYWORDS = {
    "fn", "let", "const", "ret", "if", "else", "loop", "type", "mod", "use", "export",
    "in", "step", "break", "continue", "fx", "par", "new", "true", "false", "and", "or",
    "not", "xor", "div", "mod", "self", "result", "main", "mut", "while", "for", "all",
    "any", "nil", "_", "Int", "Real", "Text", "Bool", "Void", "Map", "Float", "String",
    "ToonDoc", "ToonNode", "MStream",
}

TOKEN = re.compile(r"""
    (?P<ws>[ \t\r\n]+)
  | (?P<lcom>//[^\n]*)
  | (?P<bcom>/\*.*?\*/)
  | (?P<str>"(?:\\.|[^"\\\n])*"|'(?:\\.|[^'\\\n])*')
  | (?P<num>0[xX][0-9a-fA-F_]+|\d[\d_]*(?:\.\d[\d_]*)?(?:[eE][+-]?\d+)?)
  | (?P<id>[A-Za-z_][A-Za-z0-9_]*)
  | (?P<op>\.\.|->|==|!=|<=|>=|&&|\|\||<<|>>|\+=|-=|\*=|/=|::|.)
""", re.X | re.S)


def lex(src):
    toks = []
    pos = 0
    while pos < len(src):
        m = TOKEN.match(src, pos)
        if not m:  # unterminated string or similar: keep the rest as one token
            toks.append(("op", src[pos:]))
            break
        toks.append((m.lastgroup, m.group()))
        pos = m.end()
    return toks


def join(toks):
    return "".join(t for _, t in toks)


def code_idx(toks):
    """Indexes of the tokens that are not whitespace or comments."""
    return [i for i, (k, _) in enumerate(toks) if k not in ("ws", "lcom", "bcom")]


def header_end(src):
    """Offset just past the leading `// campaign:` header, which variants keep."""
    lines = src.splitlines(keepends=True)
    off = 0
    for line in lines:
        if line.strip().startswith("//") or not line.strip():
            off += len(line)
        else:
            break
    return off


# --- rename -------------------------------------------------------------------

def declared_names(toks):
    """Names the program declares as variables, parameters and free functions."""
    ci = code_idx(toks)
    c = [toks[i][1] for i in ci]
    names, fields, typenames = set(), set(), set()
    depth = 0
    type_depth = []  # brace depths at which a type body opened
    pending_type = False
    for j, t in enumerate(c):
        nxt = c[j + 1] if j + 1 < len(c) else ""
        prev = c[j - 1] if j else ""
        if t == "type" and re.match(r"[A-Za-z_]", nxt):
            typenames.add(nxt)
            pending_type = True
        elif t == "mod" and re.match(r"[A-Z]", nxt):
            typenames.add(nxt)
        if t == "{":
            depth += 1
            if pending_type:
                type_depth.append(depth)
                pending_type = False
            continue
        if t == "}":
            if type_depth and type_depth[-1] == depth:
                type_depth.pop()
            depth -= 1
            continue
        in_type = bool(type_depth) and depth == type_depth[-1]
        if in_type and re.match(r"[A-Za-z_]\w*$", t) and nxt == ":" and prev in (";", "{", "}"):
            fields.add(t)
        if in_type and prev == "fn":
            fields.add(t)  # a method name
        if t == "let" or t == "const":
            k = j + 1
            if k < len(c) and c[k] == "mut":
                k += 1
            if k < len(c) and c[k] == "(":
                k += 1
                while k < len(c) and c[k] != ")":
                    if re.match(r"[A-Za-z_]\w*$", c[k]) and c[k + 1] in (",", ")", ":"):
                        names.add(c[k])
                    k += 1
            elif k < len(c) and re.match(r"[A-Za-z_]\w*$", c[k]):
                names.add(c[k])
        if t in ("loop", "for", "par", "all", "any") and nxt and re.match(r"[A-Za-z_]\w*$", nxt) \
                and j + 2 < len(c) and c[j + 2] == "in":
            names.add(nxt)
        if t == "fn" and not in_type and re.match(r"[A-Za-z_]\w*$", nxt):
            names.add(nxt)
            # parameters: NAME ':' inside the following parens
            k = j + 2
            if k < len(c) and c[k] == "(":
                d = 0
                while k < len(c):
                    if c[k] == "(":
                        d += 1
                    elif c[k] == ")":
                        d -= 1
                        if d == 0:
                            break
                    elif d == 1 and re.match(r"[A-Za-z_]\w*$", c[k]) and c[k + 1] == ":" \
                            and c[k - 1] in ("(", ","):
                        names.add(c[k])
                    k += 1
        if t == "fn" and in_type:
            # a method's parameters are locals of the method
            k = j + 2
            if k < len(c) and c[k] == "(":
                d = 0
                while k < len(c):
                    if c[k] == "(":
                        d += 1
                    elif c[k] == ")":
                        d -= 1
                        if d == 0:
                            break
                    elif d == 1 and re.match(r"[A-Za-z_]\w*$", c[k]) and c[k + 1] == ":" \
                            and c[k - 1] in ("(", ","):
                        names.add(c[k])
                    k += 1
    return names - fields - typenames - KEYWORDS, fields


def t_rename(src):
    if "export" in src or "use " in src:
        return src  # module interfaces keep their names
    toks = lex(src)
    names, fields = declared_names(toks)
    ci = code_idx(toks)
    prev_code = {}
    last = None
    for i in ci:
        prev_code[i] = last
        last = i
    # A name ever read after a dot is a field or a method (extension methods
    # included: `fn inc(self: C)` is called `c.inc()`), so it keeps its name.
    dotted = {toks[i][1] for i in ci if toks[i][0] == "id" and prev_code.get(i) is not None
              and toks[prev_code[i]][1] == "."}
    names = {n for n in names if n not in fields and n not in dotted}
    if not names:
        return src
    out = []
    for i, (k, t) in enumerate(toks):
        if k == "id" and t in names:
            p = prev_code.get(i)
            if i > 0 and toks[i - 1][0] == "num":
                out.append((k, t))  # a unit glued to a number: `@cost 5s`
                continue
            if p is not None and toks[p][1] == ".":
                out.append((k, t))  # a field or method read keeps its name
                continue
            out.append((k, t + "Qz"))
        else:
            out.append((k, t))
    return join(out)


# --- synonyms -----------------------------------------------------------------

def t_synonyms(src):
    toks = lex(src)
    ci = code_idx(toks)
    out = list(toks)
    for n, i in enumerate(ci):
        k, t = toks[i]
        nxt = toks[ci[n + 1]][1] if n + 1 < len(ci) else ""
        nxt2 = toks[ci[n + 2]][1] if n + 2 < len(ci) else ""
        prev = toks[ci[n - 1]][1] if n else ""
        if t == "&&":
            out[i] = ("id", " and ")
        elif t == "||":
            out[i] = ("id", " or ")
        elif t == "!" and nxt != "=":
            out[i] = ("id", "not ")
        elif t == "^":
            out[i] = ("id", " xor ")
        elif k == "id" and t == "Real" and prev != ".":
            out[i] = ("id", "Float")
        elif k == "id" and t == "Text" and prev != ".":
            out[i] = ("id", "String")
        elif k == "id" and t == "length" and nxt == "(" and prev != ".":
            out[i] = ("id", "len")
        elif k == "id" and t == "loop" and prev != "." and nxt != "{":
            if nxt2 == "in" and re.match(r"[A-Za-z_]", nxt):
                out[i] = ("id", "for")
            else:
                out[i] = ("id", "while")
        elif k == "id" and t == "let" and nxt not in ("(", "mut"):
            out[i] = ("id", "let mut")
    return join(out)


# --- layout -------------------------------------------------------------------

def t_comments(src):
    """A comment line between every two lines, and a trailing comment on code lines."""
    cut = header_end(src)
    head, body = src[:cut], src[cut:]
    toks = lex(body)
    # Lines that end inside a string or a block comment cannot take a trailing comment.
    unsafe = set()
    line = 0
    for k, t in toks:
        n = t.count("\n")
        if n and k in ("str", "bcom"):
            unsafe.update(range(line, line + n + 1))
        line += n
    out = []
    for no, ln in enumerate(body.split("\n")):
        s = ln.rstrip()
        indent = ln[:len(ln) - len(ln.lstrip())]
        if no not in unsafe and s and not s.lstrip().startswith("//") and "//" not in s \
                and "/*" not in s and s.endswith((";", "{", "}")):
            s = s + "   // trailing note"
        out.append(indent + "// between lines")
        out.append(s)
    return head + "\n".join(out)


def t_reindent(src):
    cut = header_end(src)
    head, body = src[:cut], src[cut:]
    toks = lex(body)
    inside = set()
    line = 0
    for k, t in toks:
        n = t.count("\n")
        if n and k in ("str", "bcom"):
            inside.update(range(line + 1, line + n + 1))
        line += n
    out = []
    depth = 0
    for no, ln in enumerate(body.split("\n")):
        if no in inside:
            out.append(ln)
            continue
        s = ln.strip()
        code = re.sub(r'"(?:\\.|[^"\\])*"', '""', s.split("//")[0])
        opens, closes = code.count("{"), code.count("}")
        d = depth - (1 if s.startswith("}") else 0)
        out.append("\t" * max(d, 0) + s)
        depth += opens - closes
    return head + "\n".join(out)


# --- reorder ------------------------------------------------------------------

def top_items(src):
    """Split the body into top-level items: (kind, text), annotations kept with their fn."""
    toks = lex(src)
    items = []
    cur = []
    depth = 0
    kind = None
    for k, t in toks:
        cur.append((k, t))
        if k in ("ws", "lcom", "bcom", "str"):
            continue
        if depth == 0 and kind is None and k == "id":
            kind = t
        if t == "{":
            depth += 1
        elif t == "}":
            depth -= 1
            if depth == 0 and kind in ("fn", "type", "mod", "export"):
                items.append((kind, join(cur)))
                cur, kind = [], None
        elif t == ";" and depth == 0 and kind not in ("fn", "type", "mod", None):
            items.append((kind, join(cur)))
            cur, kind = [], None
        elif t == "@" and depth == 0 and kind is None:
            kind = "@"
        if kind == "@" and k == "id" and t == "fn":
            kind = "fn"
    tail = join(cur)
    return items, tail


def t_reorder(src):
    cut = header_end(src)
    head, body = src[:cut], src[cut:]
    if re.search(r"^\s*mod\s", body, re.M):
        return src
    items, tail = top_items(body)
    movable = [txt for kind, txt in items if kind in ("fn", "type")]
    if len(movable) < 2:
        return src
    fixed = [txt for kind, txt in items if kind not in ("fn", "type")]
    parts = [t.strip("\n") for t in fixed] + [t.strip("\n") for t in reversed(movable)]
    return head + "\n\n".join(parts) + "\n" + tail.lstrip("\n")


def t_glue(src):
    """Each top-level declaration starts on the line where the previous one closed."""
    cut = header_end(src)
    head, body = src[:cut], src[cut:]
    items, tail = top_items(body)
    if len(items) < 2:
        return src
    parts = [t.strip() for _, t in items]
    return head + " ".join(parts) + "\n" + tail.lstrip("\n")


# --- par ----------------------------------------------------------------------

def t_par(src):
    toks = lex(src)
    ci = code_idx(toks)
    out = list(toks)
    changed = False
    for n, i in enumerate(ci):
        k, t = toks[i]
        if k != "id" or t != "par":
            continue
        nxt = toks[ci[n + 1]][1] if n + 1 < len(ci) else ""
        if nxt == "{":
            out[i] = ("id", "")
            changed = True
        elif n + 2 < len(ci) and toks[ci[n + 2]][1] == "in":
            out[i] = ("id", "loop")
            changed = True
    return join(out) if changed else src


# --- wrap, flatten, parens, squeeze, crlf ---------------------------------------

def line_indent_before(toks, i):
    """The indentation of the line that holds token i."""
    for j in range(i - 1, -1, -1):
        k, t = toks[j]
        if "\n" in t:
            tail = t.rsplit("\n", 1)[1]
            return tail if k == "ws" else ""
    return ""


def t_wrap(src):
    cut = header_end(src)
    head, body = src[:cut], src[cut:]
    toks = lex(body)
    out = []
    stack = []
    # The body starts a line: an annotation there takes its whole line too.
    at_line_start_annot = bool(toks) and toks[0][1].startswith("@")
    changed = False
    skip_ws = False
    for i, (k, t) in enumerate(toks):
        if skip_ws:
            skip_ws = False
            if k == "ws" and "\n" not in t:
                continue
        if k == "ws" and "\n" in t:
            at_line_start_annot = False
            nxt = toks[i + 1][1] if i + 1 < len(toks) else ""
            at_line_start_annot = nxt.startswith("@")
        if k in ("ws", "lcom", "bcom", "str", "num", "id"):
            out.append((k, t))
            if k == "op":
                pass
            continue
        if t in ("(", "["):
            stack.append(t)
        elif t in (")", "]"):
            if stack:
                stack.pop()
        elif t == "{":
            stack.append("{")
        elif t == "}":
            if stack:
                stack.pop()
        if t == "," and stack and stack[-1] in ("(", "[") and not at_line_start_annot:
            out.append(("op", ",\n" + line_indent_before(toks, i) + "        "))
            skip_ws = True
            changed = True
            continue
        out.append((k, t))
    return head + join(out) if changed else src


def t_flatten(src):
    """Annotations keep their own lines (ANN-001: an annotation takes its whole line)."""
    cut = header_end(src)
    head, body = src[:cut], src[cut:]
    toks = lex(body)
    out = []
    line_annot = bool(toks) and toks[0][1] == "@"
    for i, (k, t) in enumerate(toks):
        if k == "lcom":
            continue
        if k == "bcom" or (k == "ws" and "\n" in t):
            nxt = next((tt for kk, tt in toks[i + 1:] if kk not in ("ws", "lcom", "bcom")), "")
            if "\n" in t and (line_annot or nxt == "@"):
                out.append(("ws", "\n"))
                line_annot = nxt == "@"
            else:
                out.append(("ws", " "))
            continue
        out.append((k, t))
    flat = join(out).strip()
    return head + flat + "\n" if flat != body.strip() else src


def t_parens(src):
    """`let x: T = E;` -> `let x: T = (E);`, `x = E;` and `ret E;` likewise. Skips a value that
    is a literal list, map, tuple or record (`[`, `{`, `(`, `new`), one with a top-level comma,
    a tuple annotation or destructure, and every `ret` in a program with tuple returns."""
    toks = lex(src)
    ci = code_idx(toks)
    has_tuple_fn = bool(re.search(r"->\s*\(", src))
    out = list(toks)
    changed = False
    n = 0
    while n < len(ci):
        i = ci[n]
        k, t = toks[i]
        start = None
        prev = toks[ci[n - 1]][1] if n else ";"
        if t == "ret" and not has_tuple_fn:
            start = n + 1
        elif t == "=" and k == "op":
            # the statement this `=` belongs to starts after the last ; { } before it
            m = n - 1
            while m >= 0 and toks[ci[m]][1] not in (";", "{", "}"):
                m -= 1
            first = toks[ci[m + 1]][1] if m + 1 < n else ""
            stmt = [toks[ci[x]][1] for x in range(m + 1, n)]
            if first in ("let", "const") and "(" not in stmt:
                start = n + 1
            elif first not in ("let", "const", "type", "fn", "loop", "if", "while", "for", "par", "fx",
                               "@pre", "@post", "@") and k == "op" and "(" not in stmt and ":" not in stmt:
                start = n + 1
        if start is None or start >= len(ci):
            n += 1
            continue
        first_tok = toks[ci[start]][1]
        if first_tok in ("(", "[", "{", "new", ";"):
            n += 1
            continue
        # find the end: the `;` at depth 0
        depth = 0
        e = start
        bad = False
        while e < len(ci):
            tt = toks[ci[e]][1]
            if tt in ("(", "[", "{"):
                depth += 1
            elif tt in (")", "]", "}"):
                depth -= 1
                if depth < 0:
                    bad = True
                    break
            elif tt == "," and depth == 0:
                bad = True
                break
            elif tt == ";" and depth == 0:
                break
            e += 1
        if bad or e >= len(ci) or e == start:
            n += 1
            continue
        a, b = ci[start], ci[e - 1]
        out[a] = (toks[a][0], "(" + toks[a][1])
        out[b] = (out[b][0], out[b][1] + ")")
        changed = True
        n = e + 1
    return join(out) if changed else src


SQUEEZE = set("()[]{},;")


def t_squeeze(src):
    cut = header_end(src)
    head, body = src[:cut], src[cut:]
    toks = lex(body)
    out = []
    changed = False
    for i, (k, t) in enumerate(toks):
        if k == "ws" and "\n" not in t:
            prev = toks[i - 1][1] if i else ""
            nxt = toks[i + 1][1] if i + 1 < len(toks) else ""
            if (prev in SQUEEZE and toks[i - 1][0] == "op") or (nxt in SQUEEZE and toks[i + 1][0] == "op"):
                if nxt.startswith("//") or nxt.startswith("/*"):
                    out.append((k, t))
                    continue
                changed = True
                continue
        out.append((k, t))
    return head + join(out) if changed else src


def t_crlf(src):
    return src.replace("\r\n", "\n").replace("\n", "\r\n")


FUNCS = {"rename": t_rename, "synonyms": t_synonyms, "comments": t_comments,
         "reindent": t_reindent, "reorder": t_reorder, "glue": t_glue, "par": t_par,
         "wrap": t_wrap, "flatten": t_flatten, "parens": t_parens, "squeeze": t_squeeze,
         "crlf": t_crlf}

# The reformat-invariance lap's layout transforms (tests/tools/reformat_invariance.py),
# run over the campaign's programs too, as `lap-<name>`.
try:
    import importlib.util as _ilu
    import os as _os
    _lap = _os.path.join(_os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))),
                         "tests", "tools", "reformat_invariance.py")
    _spec = _ilu.spec_from_file_location("reformat_invariance", _lap)
    _mod = _ilu.module_from_spec(_spec)
    _spec.loader.exec_module(_mod)
    for _name, _fn in _mod.TRANSFORMS.items():
        if _name in ("indent2", "indent8", "argsnofn"):
            continue  # near-duplicates of indenttab / args
        FUNCS["lap-" + _name] = _fn
        TRANSFORMS.append("lap-" + _name)
except Exception:  # the lap is optional; the campaign's own transforms still run
    pass


def selected(spec):
    spec = str(spec or "all")
    if spec == "none":
        return []
    parts = [p for p in spec.split(",") if p]
    chosen = list(TRANSFORMS) if (not parts or parts[0] == "all" or parts[0].startswith("-")) else []
    for p in parts:
        if p == "all":
            continue
        if p.startswith("-"):
            if p[1:] in chosen:
                chosen.remove(p[1:])
        elif p in FUNCS and p not in chosen:
            chosen.append(p)
    return chosen


def variants(src, spec="all"):
    for name in selected(spec):
        try:
            yield name, FUNCS[name](src)
        except Exception:  # a transform that cannot handle a program skips it
            continue


if __name__ == "__main__":
    import sys
    text = open(sys.argv[1], encoding="utf-8").read()
    which = sys.argv[2] if len(sys.argv) > 2 else "rename"
    sys.stdout.write(FUNCS[which](text))
