#!/usr/bin/env python3
"""Random Aether programs whose expected stdout comes from a Python model.

Each generator builds a typed program and evaluates it with a model of the
semantics the guides document, then writes NAME.aether and NAME.out for
tools/aether_campaign.py. A value the model says would stop the program
(overflow, a zero divisor, an index out of range) is drawn again, so a
generated program always runs to its end.

  ints    Int and Bool expressions: + - * div % & | ^ << >> unary -, comparisons,
          && || !, if-expressions. Each is printed twice: with literal leaves
          (constant folding) and with leaves read from an array (run time).
  reals   Real arithmetic, mixed Int/Real, println's shortest form, format_float,
          the :w:p print spec, floor/ceil/trunc, abs/min/max/sqrt.
  text    slices, indexing, concat, upper/lower (ASCII), trim, replace, repeat,
          reversed, index_of, count, contains, starts/ends_with, split/join,
          comparisons, the is_* classes; strings include non-ASCII and astral
          characters.
  arrays  append, concat, element and slice writes, slices, sorted, reversed,
          unique, sum, min_of/max_of, count, index_of, binary_search,
          lower_bound, [v; n], ==, nested copies, array parameters written in place.
  maps    Map[Text, Int] and Map[Int, Text]: insert, overwrite, remove,
          re-insert, get, has, in, keys, values, length, ==, println.
  records an array of records with a default field and a method: field and
          element writes, `+=` on fields, references through `let` and through an
          array copy (references, not records), sorted_by / sorted_by_desc
          (stable), filters, sums, a method's Real.
  tuples  tuple-returning functions and methods (D118) in random layouts, `let (a, b)`,
          `t.0`, annotations (wrapped or not), tuples passed on through calls.

Usage:
  python3 tools/aether_campaign_gen.py KIND SEED [--count N] [--out DIR] [--prefix P]
"""
import argparse
import math
import os
import random

INT_MIN, INT_MAX = -(1 << 63), (1 << 63) - 1
MASK = (1 << 64) - 1


class Stop(Exception):
    """The model says the program would stop here."""


def chk(v):
    if v < INT_MIN or v > INT_MAX:
        raise Stop("overflow")
    return v


def wrap(v):
    v &= MASK
    return v - (1 << 64) if v >= (1 << 63) else v


def tdiv(a, b):
    if b == 0:
        raise Stop("div0")
    q = abs(a) // abs(b)
    return chk(q if (a >= 0) == (b >= 0) else -q)


def tmod(a, b):
    if b == 0:
        raise Stop("div0")
    r = abs(a) % abs(b)
    return -r if a < 0 else r


def shl(a, b):
    if b < 0:
        raise Stop("negshift")
    return 0 if b >= 64 else wrap(a << b)


def shr(a, b):
    if b < 0:
        raise Stop("negshift")
    return a >> min(b, 64)


def btext(b):
    return "true" if b else "false"


HEADER = "// campaign: area=gen-{kind} oracle=out meta={meta}\n// campaign: seed={seed} generator=tools/aether_campaign_gen.py\n"

# ---------------------------------------------------------------------------
# ints
# ---------------------------------------------------------------------------

# Aether precedence, loosest (1) to tightest (10).
PREC = {"||": 1, "&&": 2, "|": 3, "^": 4, "&": 5, "==": 6, "!=": 6,
        "<": 7, "<=": 7, ">": 7, ">=": 7, "<<": 8, ">>": 8,
        "+": 9, "-": 9, "*": 10, "%": 10, "div": 10}
CMP = {"==", "!=", "<", "<=", ">", ">="}
BITW = {"&", "|", "^"}

EDGE = [0, 1, -1, 2, -2, 3, 7, 10, -10, 31, 32, 63, 64, 100, 255, 256, 1000,
        2147483647, -2147483648, 2147483648, 4294967295, 4294967296,
        1 << 62, -(1 << 62), INT_MAX, INT_MIN, INT_MAX - 1, INT_MIN + 1,
        123456789, -987654321, 3037000499, 3037000500]


class IntGen:
    def __init__(self, rng):
        self.rng = rng
        self.leaves = []

    def leaf(self):
        r = self.rng
        v = r.choice(EDGE) if r.random() < 0.45 else r.randint(-1000, 1000)
        self.leaves.append(v)
        return ("leaf", len(self.leaves) - 1)

    def gen(self, ty, depth):
        r = self.rng
        if ty == "Int":
            if depth <= 0 or r.random() < 0.25:
                return self.leaf()
            c = r.random()
            if c < 0.07:
                return ("neg", self.gen("Int", depth - 1))
            if c < 0.12:
                return ("if", self.gen("Bool", depth - 1), self.gen("Int", depth - 1), self.gen("Int", depth - 1))
            op = r.choice(["+", "-", "*", "div", "%", "&", "|", "^", "<<", ">>", "+", "-", "*"])
            if op in ("<<", ">>"):
                return ("bin", op, self.gen("Int", depth - 1), ("lit", r.choice([0, 1, 2, 3, 7, 31, 32, 33, 62, 63, 64, 65, 100])))
            return ("bin", op, self.gen("Int", depth - 1), self.gen("Int", depth - 1))
        # Bool
        if depth <= 0 or r.random() < 0.3:
            op = r.choice(sorted(CMP))
            return ("bin", op, self.gen("Int", max(depth - 1, 0)), self.gen("Int", max(depth - 1, 0)))
        c = r.random()
        if c < 0.15:
            return ("not", self.gen("Bool", depth - 1))
        op = r.choice(["&&", "||", "&&", "||", "&", "|", "^", "==", "!="])
        return ("bin", op, self.gen("Bool", depth - 1), self.gen("Bool", depth - 1))

    def ev(self, n):
        k = n[0]
        if k == "leaf":
            return self.leaves[n[1]]
        if k == "lit":
            return n[1]
        if k == "neg":
            return chk(-self.ev(n[1]))
        if k == "not":
            return not self.ev(n[1])
        if k == "if":
            return self.ev(n[2]) if self.ev(n[1]) else self.ev(n[3])
        op, a, b = n[1], n[2], n[3]
        if op == "&&":
            return self.ev(a) and self.ev(b)
        if op == "||":
            return self.ev(a) or self.ev(b)
        x, y = self.ev(a), self.ev(b)
        if op == "+":
            return chk(x + y)
        if op == "-":
            return chk(x - y)
        if op == "*":
            return chk(x * y)
        if op == "div":
            return tdiv(x, y)
        if op == "%":
            return tmod(x, y)
        if op == "&":
            return (x & y) if not isinstance(x, bool) else (x and y)
        if op == "|":
            return (x | y) if not isinstance(x, bool) else (x or y)
        if op == "^":
            return (x ^ y) if not isinstance(x, bool) else (x != y)
        if op == "<<":
            return shl(x, y)
        if op == ">>":
            return shr(x, y)
        return {"==": x == y, "!=": x != y, "<": x < y, "<=": x <= y, ">": x > y, ">=": x >= y}[op]

    def render(self, n, leafref, parent=None, side=None):
        """Source text with the parentheses the tree needs, plus some redundant ones."""
        k = n[0]
        r = self.rng
        if k == "leaf":
            v = self.leaves[n[1]]
            s = leafref(n[1], v)
            if s.startswith("-") and parent is not None:
                return "(" + s + ")" if r.random() < 0.5 or parent in ("neg",) else s
            return s
        if k == "lit":
            return str(n[1])
        if k == "neg":
            return "-(" + self.render(n[1], leafref, "neg") + ")"
        if k == "not":
            s = "!(" + self.render(n[1], leafref, "not") + ")"
            # spec 2.4: a bare `!X` as a comparison operand is PREC-001
            return "(" + s + ")" if parent in CMP else s
        if k == "if":
            s = "if %s { %s } else { %s }" % (self.render(n[1], leafref), self.render(n[2], leafref),
                                            self.render(n[3], leafref))
            return "(" + s + ")" if parent is not None else s
        op, a, b = n[1], n[2], n[3]
        sa = self.render(a, leafref, op, "l")
        sb = self.render(b, leafref, op, "r")
        s = "%s %s %s" % (sa, op, sb)
        need = False
        if parent is not None and parent not in ("neg", "not"):
            pp, mp = PREC[parent], PREC[op]
            if mp < pp:
                need = True
            elif mp == pp and side == "r":
                need = True  # every binary operator is left-associative
            # comparisons do not chain, and bitwise against comparison is PREC-001
            if (op in CMP and parent in CMP) or (op in CMP and parent in BITW) or \
                    (op in BITW and parent in CMP) or (op in ("<<", ">>") and parent in BITW) or \
                    (op in BITW and parent in ("<<", ">>")):
                need = True
        if need or (parent is not None and r.random() < 0.12):
            s = "(" + s + ")"
        return s


def lit(v):
    if v == INT_MIN:
        return "(-9223372036854775807 - 1)"
    return str(v)


def gen_ints(seed, nexpr=24):
    rng = random.Random(seed)
    lines_main = []
    out = []
    vals = []
    exprs = []
    while len(exprs) < nexpr:
        g = IntGen(rng)
        ty = "Int" if rng.random() < 0.65 else "Bool"
        tree = g.gen(ty, rng.randint(1, 4))
        try:
            v = g.ev(tree)
        except Stop:
            continue
        base = len(vals)
        vals.extend(g.leaves)
        exprs.append((g, tree, ty, v, base))
    for i, (g, tree, ty, v, base) in enumerate(exprs):
        folded = g.render(tree, lambda j, val: lit(val))
        runtime = g.render(tree, lambda j, val, base=base: "v[%d]" % (base + j))
        sval = btext(v) if ty == "Bool" else str(v)
        lines_main.append("        let a%d: %s = %s;" % (i, ty, folded))
        lines_main.append("        let b%d: %s = %s;" % (i, ty, runtime))
        lines_main.append('        println("e%d ", a%d, " ", b%d);' % (i, i, i))
        out.append("e%d %s %s\n" % (i, sval, sval))
    arr = ", ".join(lit(x) for x in vals)
    src = HEADER.format(kind="ints", seed=seed, meta="all") + \
        "// Each value twice: literal leaves (folded) and array leaves (run time).\n" + \
        "fn main() -> Void {\n    let v: Int[] = [%s];\n    fx {\n%s\n    }\n}\n" % (arr, "\n".join(lines_main))
    return src, "".join(out)


# ---------------------------------------------------------------------------
# reals
# ---------------------------------------------------------------------------

REAL_POOL = [0.1, 0.2, 0.3, 0.5, 1.5, 2.5, -2.5, 3.25, -0.75, 10.0, 100.0, 1e10, 1e-3,
             123.456, -98.6, 0.125, 7.0, 1e15, 2.0, 3.0, 0.07, 1.1, 2.675, 1e16, 0.0]


def rlit(x):
    s = repr(x)
    if "e" in s or "inf" in s or "nan" in s:
        # an exponent literal: keep the shortest repr, which Aether lexes
        return s if "e" in s else None
    return s


class RealGen:
    def __init__(self, rng):
        self.rng = rng

    def gen(self, depth):
        r = self.rng
        if depth <= 0 or r.random() < 0.3:
            if r.random() < 0.2:
                return ("int", r.choice([0, 1, 2, 3, -4, 10, 7]))
            return ("lit", r.choice(REAL_POOL))
        c = r.random()
        if c < 0.08:
            return ("fn", r.choice(["abs", "sqrt", "sqr"]), self.gen(depth - 1))
        if c < 0.14:
            return ("fn2", r.choice(["min", "max"]), self.gen(depth - 1), self.gen(depth - 1))
        return ("bin", r.choice(["+", "-", "*", "/"]), self.gen(depth - 1), self.gen(depth - 1))

    def ev(self, n):
        k = n[0]
        if k == "lit":
            return n[1]
        if k == "int":
            return n[1]
        if k == "fn":
            x = float(self.ev(n[2]))
            if n[1] == "abs":
                return abs(x)
            if n[1] == "sqrt":
                if x < 0:
                    raise Stop("sqrt")
                return math.sqrt(x)
            return x * x
        if k == "fn2":
            a, b = float(self.ev(n[2])), float(self.ev(n[3]))
            return min(a, b) if n[1] == "min" else max(a, b)
        op, a, b = n[1], self.ev(n[2]), self.ev(n[3])
        if op == "+":
            v = a + b
        elif op == "-":
            v = a - b
        elif op == "*":
            v = a * b
        else:
            if b == 0:
                raise Stop("div0")
            v = a / b
        if isinstance(v, int):
            chk(v)
        if isinstance(v, float) and (math.isinf(v) or math.isnan(v) or abs(v) > 1e300):
            raise Stop("inf")
        return v

    def has_real(self, n):
        k = n[0]
        if k == "lit" or k in ("fn", "fn2"):
            return k == "lit" or n[1] in ("sqrt",) or k == "fn2" or self.has_real(n[2])
        if k == "int":
            return False
        return n[1] == "/" or self.has_real(n[2]) or self.has_real(n[3])

    def render(self, n, parent=None, side=None):
        k = n[0]
        if k == "lit":
            s = rlit(n[1])
            return "(" + s + ")" if s.startswith("-") and parent else s
        if k == "int":
            s = str(n[1])
            return "(" + s + ")" if s.startswith("-") and parent else s
        if k == "fn":
            inner = self.render(n[2])
            if n[1] in ("sqrt", "sqr") and not self.has_real(n[2]):
                inner = "real(" + inner + ")"
            return "%s(%s)" % (n[1], inner)
        if k == "fn2":
            a, b = self.render(n[2]), self.render(n[3])
            if not self.has_real(n[2]):
                a = "real(" + a + ")"
            if not self.has_real(n[3]):
                b = "real(" + b + ")"
            return "%s(%s, %s)" % (n[1], a, b)
        op = n[1]
        p = {"+": 1, "-": 1, "*": 2, "/": 2}
        s = "%s %s %s" % (self.render(n[2], op, "l"), op, self.render(n[3], op, "r"))
        if parent and parent in p and (p[op] < p[parent] or (p[op] == p[parent] and side == "r")):
            s = "(" + s + ")"
        return s


def gen_reals(seed, nexpr=22):
    rng = random.Random(seed)
    body, out = [], []
    i = 0
    tries = 0
    while i < nexpr and tries < 5000:
        tries += 1
        g = RealGen(rng)
        tree = g.gen(rng.randint(1, 4))
        if not g.has_real(tree):
            continue
        try:
            v = float(g.ev(tree))
        except Stop:
            continue
        src = g.render(tree)
        body.append("        let r%d: Real = %s;" % (i, src))
        d = rng.choice([0, 1, 2, 3, 6])
        w = rng.choice([0, 8, 12])
        line = ['"r%d "' % i, "r%d" % i, '" "', "format_float(r%d, %d)" % (i, d), '" "', "r%d:%d:%d" % (i, w, d)]
        exp = "r%d %r %s %s" % (i, v, "%.*f" % (d, v), "%*.*f" % (w, d, v))
        if abs(v) < 1e15:
            frac2 = abs(v * 2 - round(v * 2))
            if frac2 > 1e-9:  # floor/ceil/trunc/round of a value that is not a half
                line += ['" "', "floor(r%d)" % i, '" "', "ceil(r%d)" % i, '" "', "trunc(r%d)" % i,
                         '" "', "round(r%d)" % i]
                exp += " %d %d %d %d" % (math.floor(v), math.ceil(v), math.trunc(v),
                                         int(math.floor(abs(v) + 0.5)) * (1 if v >= 0 else -1))
        body.append("        println(%s);" % ", ".join(line))
        out.append(exp + "\n")
        i += 1
    src = HEADER.format(kind="reals", seed=seed, meta="all") + \
        "fn main() -> Void {\n    fx {\n%s\n    }\n}\n" % "\n".join(body)
    return src, "".join(out)


# ---------------------------------------------------------------------------
# text
# ---------------------------------------------------------------------------

TEXT_POOL = ["hello", "Hello World", "  padded  ", "a,b,,c", "x", "", "café", "naïve résumé",
             "日本語", "mixed Été ABC", "tab\there", "12345", "abc123", "ABC", "aaaa",
             "\U0001F600 emoji \U0001F389", "straße", "one two  three", "--a--b--", "éé"]
SEPS = [",", " ", "--", "a", "é", "  ", "b"]
ASCII_SPACE = " \t\n\r\f\v"


def upper_ascii(s):
    return "".join(chr(ord(c) - 32) if "a" <= c <= "z" else c for c in s)


def lower_ascii(s):
    return "".join(chr(ord(c) + 32) if "A" <= c <= "Z" else c for c in s)


def trim_ascii(s):
    return s.strip(ASCII_SPACE)


def tlit(s):
    """An Aether text literal for s, astral characters written as UTF-8."""
    out = []
    for c in s:
        if c == '"':
            out.append('\\"')
        elif c == "\\":
            out.append("\\\\")
        elif c == "\n":
            out.append("\\n")
        elif c == "\t":
            out.append("\\t")
        else:
            out.append(c)
    return '"' + "".join(out) + '"'


def gen_text(seed, nops=26):
    rng = random.Random(seed)
    body, out = [], []
    vars_ = []  # (name, value)
    for i in range(4):
        s = rng.choice(TEXT_POOL)
        body.append("    let s%d: Text = %s;" % (i, tlit(s)))
        vars_.append(("s%d" % i, s))
    k = 0
    while k < nops:
        name, s = rng.choice(vars_)
        name2, s2 = rng.choice(vars_)
        n = len(s)
        op = rng.choice(["slice", "from", "to", "index", "concat", "upper", "lower", "trim", "replace",
                         "repeat", "reversed", "index_of", "count", "contains", "starts", "ends", "split",
                         "length", "less", "eq", "is", "setchar", "slicewrite"])
        res_t = "Text"
        if op == "slice":
            a, b = rng.randint(0, n + 2), rng.randint(0, n + 3)
            expr, val = "%s[%d..%d]" % (name, a, b), s[a:b] if a <= b else ""
        elif op == "from":
            a = rng.randint(0, n + 2)
            expr, val = "%s[%d..]" % (name, a), s[a:]
        elif op == "to":
            b = rng.randint(0, n + 2)
            expr, val = "%s[..%d]" % (name, b), s[:b]
        elif op == "index":
            if n == 0:
                continue
            i = rng.randint(0, n - 1)
            expr, val = "%s[%d]" % (name, i), s[i]
        elif op == "concat":
            expr, val = "%s + %s" % (name, name2), s + s2
        elif op == "upper":
            expr, val = "upper(%s)" % name, upper_ascii(s)
        elif op == "lower":
            expr, val = "lower(%s)" % name, lower_ascii(s)
        elif op == "trim":
            expr, val = "trim(%s)" % name, trim_ascii(s)
        elif op == "replace":
            old = rng.choice(["a", "l", " ", "", "é", "--", s[:2] if n >= 2 else "q"])
            new = rng.choice(["", "X", "üü", "<>"])
            expr = "replace(%s, %s, %s)" % (name, tlit(old), tlit(new))
            val = s if old == "" else s.replace(old, new)
        elif op == "repeat":
            c = rng.randint(-1, 3)
            expr, val = "repeat(%s, %d)" % (name, c), s * max(c, 0)
        elif op == "reversed":
            expr, val = "reversed(%s)" % name, s[::-1]
        elif op == "index_of":
            x = rng.choice(["a", "l", " ", "é", "o W", "zz", s[1:3] if n >= 3 else "q"])
            expr, val, res_t = "index_of(%s, %s)" % (name, tlit(x)), s.find(x), "Int"
        elif op == "count":
            x = rng.choice(["a", "l", " ", "", "é", "aa", "--"])
            expr, val, res_t = "count(%s, %s)" % (name, tlit(x)), (0 if x == "" else s.count(x)), "Int"
        elif op == "contains":
            x = rng.choice(["a", "World", "", "é", "zz"])
            expr, val, res_t = "contains(%s, %s)" % (name, tlit(x)), x in s, "Bool"
        elif op == "starts":
            x = s[:rng.randint(0, n)] if rng.random() < 0.6 else rng.choice(["h", "é", "  "])
            expr, val, res_t = "starts_with(%s, %s)" % (name, tlit(x)), s.startswith(x), "Bool"
        elif op == "ends":
            x = s[rng.randint(0, n):] if rng.random() < 0.6 else rng.choice(["d", "é", "  "])
            expr, val, res_t = "ends_with(%s, %s)" % (name, tlit(x)), s.endswith(x), "Bool"
        elif op == "split":
            sep = rng.choice(SEPS)
            parts = s.split(sep)
            j = rng.choice([" | ", "", "·"])
            expr = "join(split(%s, %s), %s)" % (name, tlit(sep), tlit(j))
            val = j.join(parts)
            body.append("    let p%d: Text[] = split(%s, %s);" % (k, name, tlit(sep)))
            body.append('    fx { println("n%d=", length(p%d)); }' % (k, k))
            out.append("n%d=%d\n" % (k, len(parts)))
        elif op == "length":
            expr, val, res_t = "length(%s)" % name, n, "Int"
        elif op == "less":
            expr, val, res_t = "%s < %s" % (name, name2), s < s2, "Bool"
        elif op == "eq":
            expr, val, res_t = "%s == %s" % (name, name2), s == s2, "Bool"
        elif op == "is":
            cls = rng.choice(["is_digit", "is_alpha", "is_alnum", "is_space", "is_upper", "is_lower"])
            pred = {"is_digit": lambda c: c in "0123456789",
                    "is_alpha": lambda c: ("a" <= c <= "z") or ("A" <= c <= "Z"),
                    "is_alnum": lambda c: ("a" <= c <= "z") or ("A" <= c <= "Z") or c in "0123456789",
                    "is_space": lambda c: c in ASCII_SPACE,
                    "is_upper": lambda c: "A" <= c <= "Z",
                    "is_lower": lambda c: "a" <= c <= "z"}[cls]
            expr, val, res_t = "%s(%s)" % (cls, name), (n > 0 and all(pred(c) for c in s)), "Bool"
        elif op == "setchar":
            if n == 0:
                continue
            i = rng.randint(0, n - 1)
            ch = rng.choice(["Z", "é", "_"])
            t = "w%d" % k
            body.append("    let %s: Text = %s;" % (t, name))
            body.append("    %s[%d] = %s;" % (t, i, tlit(ch)))
            expr, val = t, s[:i] + ch + s[i + 1:]
        elif op == "slicewrite":
            a = rng.randint(0, n)
            b = rng.randint(a, n)
            rep = rng.choice(["", "J", "ééé", "--"])
            t = "w%d" % k
            body.append("    let %s: Text = %s;" % (t, name))
            body.append("    %s[%d..%d] = %s;" % (t, a, b, tlit(rep)))
            expr, val = t, s[:a] + rep + s[b:]
        body.append("    let t%d: %s = %s;" % (k, res_t, expr))
        if res_t == "Text":
            body.append('    fx { println("t%d=[", t%d, "] ", length(t%d)); }' % (k, k, k))
            out.append("t%d=[%s] %d\n" % (k, val, len(val)))
            if rng.random() < 0.4:
                vars_.append(("t%d" % k, val))
        elif res_t == "Bool":
            body.append('    fx { println("t%d=", t%d); }' % (k, k))
            out.append("t%d=%s\n" % (k, btext(val)))
        else:
            body.append('    fx { println("t%d=", t%d); }' % (k, k))
            out.append("t%d=%d\n" % (k, val))
        k += 1
    src = HEADER.format(kind="text", seed=seed, meta="all") + \
        "fn main() -> Void {\n%s\n}\n" % "\n".join(body)
    return src, "".join(out)


# ---------------------------------------------------------------------------
# arrays
# ---------------------------------------------------------------------------

SHOW = """fn show(tag: Text, xs: Int[]) -> Void {
    fx {
        print(tag, "=[");
        loop i in 0..length(xs) {
            if i > 0 { print(", "); }
            print(xs[i]);
        }
        println("]");
    }
}

fn bump(xs: Int[], i: Int, by: Int) -> Void {
    xs[i] = xs[i] + by;
}

fn grow(xs: Int[], v: Int) -> Void {
    xs = xs + [v];
}
"""


def show(tag, xs):
    return "%s=[%s]\n" % (tag, ", ".join(str(x) for x in xs))


def ilist(xs):
    return "[" + ", ".join(str(x) for x in xs) + "]"


def gen_arrays(seed, nops=28):
    rng = random.Random(seed)
    body, out = [], []
    arrs = {}
    for i in range(3):
        xs = [rng.randint(-20, 20) for _ in range(rng.randint(0, 7))]
        body.append("    let x%d: Int[] = %s;" % (i, ilist(xs)))
        arrs["x%d" % i] = xs
    k = 0
    while k < nops:
        name = rng.choice(sorted(arrs))
        xs = arrs[name]
        n = len(xs)
        other = rng.choice(sorted(arrs))
        op = rng.choice(["append", "appendmany", "concat", "set", "slice", "from", "to", "slicewrite",
                         "sorted", "sorted_desc", "reversed", "unique", "sum", "minmax", "count",
                         "index_of", "contains", "bsearch", "lower_bound", "fill", "eq", "bump",
                         "grow", "pop", "copyedit", "nested", "plusassign"])
        tag = "k%d" % k
        if op == "append":
            v = rng.randint(-50, 50)
            body.append("    %s = %s + [%d];" % (name, name, v))
            xs.append(v)
            body.append('    show("%s", %s);' % (tag, name))
            out.append(show(tag, xs))
        elif op == "appendmany":
            vs = [rng.randint(-9, 9) for _ in range(rng.randint(0, 3))]
            body.append("    %s = %s + %s;" % (name, name, ilist(vs)))
            xs.extend(vs)
            body.append('    show("%s", %s);' % (tag, name))
            out.append(show(tag, xs))
        elif op == "plusassign":
            vs = [rng.randint(-9, 9) for _ in range(rng.randint(1, 3))]
            body.append("    %s += %s;" % (name, ilist(vs)))
            xs.extend(vs)
            body.append('    show("%s", %s);' % (tag, name))
            out.append(show(tag, xs))
        elif op == "concat":
            body.append("    let c%d: Int[] = %s + %s;" % (k, name, other))
            body.append('    show("%s", c%d);' % (tag, k))
            out.append(show(tag, xs + arrs[other]))
        elif op == "set":
            if n == 0:
                continue
            i, v = rng.randint(0, n - 1), rng.randint(-99, 99)
            body.append("    %s[%d] = %d;" % (name, i, v))
            xs[i] = v
            body.append('    show("%s", %s);' % (tag, name))
            out.append(show(tag, xs))
        elif op == "slice":
            a = rng.randint(0, n)
            b = rng.randint(a, n)
            body.append("    let c%d: Int[] = %s[%d..%d];" % (k, name, a, b))
            body.append('    show("%s", c%d);' % (tag, k))
            out.append(show(tag, xs[a:b]))
        elif op == "from":
            a = rng.randint(0, n)
            body.append("    let c%d: Int[] = %s[%d..];" % (k, name, a))
            body.append('    show("%s", c%d);' % (tag, k))
            out.append(show(tag, xs[a:]))
        elif op == "to":
            b = rng.randint(0, n)
            body.append("    let c%d: Int[] = %s[..%d];" % (k, name, b))
            body.append('    show("%s", c%d);' % (tag, k))
            out.append(show(tag, xs[:b]))
        elif op == "slicewrite":
            a = rng.randint(0, n)
            b = rng.randint(a, n)
            vs = [rng.randint(-9, 9) for _ in range(rng.randint(0, 3))]
            body.append("    %s[%d..%d] = %s;" % (name, a, b, ilist(vs)))
            xs[a:b] = vs
            body.append('    show("%s", %s);' % (tag, name))
            out.append(show(tag, xs))
        elif op in ("sorted", "sorted_desc", "reversed", "unique"):
            body.append("    let c%d: Int[] = %s(%s);" % (k, op, name))
            res = {"sorted": sorted(xs), "sorted_desc": sorted(xs, reverse=True), "reversed": xs[::-1],
                   "unique": list(dict.fromkeys(xs))}[op]
            body.append('    show("%s", c%d);' % (tag, k))
            out.append(show(tag, res))
        elif op == "sum":
            body.append('    fx { println("%s=", sum(%s)); }' % (tag, name))
            out.append("%s=%d\n" % (tag, sum(xs)))
        elif op == "minmax":
            if n == 0:
                continue
            body.append('    fx { println("%s=", min_of(%s), " ", max_of(%s)); }' % (tag, name, name))
            out.append("%s=%d %d\n" % (tag, min(xs), max(xs)))
        elif op in ("count", "index_of", "contains"):
            v = rng.choice(xs) if xs and rng.random() < 0.7 else rng.randint(-20, 20)
            res = {"count": xs.count(v), "index_of": xs.index(v) if v in xs else -1,
                   "contains": btext(v in xs)}[op]
            body.append('    fx { println("%s=", %s(%s, %d)); }' % (tag, op, name, v))
            out.append("%s=%s\n" % (tag, res))
        elif op in ("bsearch", "lower_bound"):
            s = sorted(xs)
            v = rng.choice(s) if s and rng.random() < 0.6 else rng.randint(-25, 25)
            body.append("    let c%d: Int[] = sorted(%s);" % (k, name))
            if op == "bsearch":
                res = s.index(v) if v in s else -1
                body.append('    fx { println("%s=", binary_search(c%d, %d)); }' % (tag, k, v))
            else:
                import bisect
                res = bisect.bisect_left(s, v)
                body.append('    fx { println("%s=", lower_bound(c%d, %d)); }' % (tag, k, v))
            out.append("%s=%d\n" % (tag, res))
        elif op == "fill":
            v, c = rng.randint(-5, 5), rng.randint(-1, 5)
            body.append("    let c%d: Int[] = [%d; %d];" % (k, v, c))
            body.append('    show("%s", c%d);' % (tag, k))
            out.append(show(tag, [v] * max(c, 0)))
        elif op == "eq":
            body.append('    fx { println("%s=", %s == %s, " ", %s != %s); }' % (tag, name, other, name, other))
            out.append("%s=%s %s\n" % (tag, btext(xs == arrs[other]), btext(xs != arrs[other])))
        elif op == "bump":
            if n == 0:
                continue
            i, by = rng.randint(0, n - 1), rng.randint(1, 9)
            body.append("    bump(%s, %d, %d);" % (name, i, by))
            xs[i] += by
            body.append('    show("%s", %s);' % (tag, name))
            out.append(show(tag, xs))
        elif op == "grow":
            v = rng.randint(-9, 9)
            body.append("    grow(%s, %d);" % (name, v))
            xs.append(v)
            body.append('    show("%s", %s);' % (tag, name))
            out.append(show(tag, xs))
        elif op == "pop":
            if n == 0:
                continue
            body.append("    %s = %s[..length(%s) - 1];" % (name, name, name))
            xs.pop()
            body.append('    show("%s", %s);' % (tag, name))
            out.append(show(tag, xs))
        elif op == "copyedit":
            if n == 0:
                continue
            body.append("    let c%d: Int[] = %s;" % (k, name))
            body.append("    c%d[0] = 777;" % k)
            body.append('    show("%s", %s);' % (tag, name))
            body.append('    show("%sc", c%d);' % (tag, k))
            out.append(show(tag, xs))
            out.append(show(tag + "c", [777] + xs[1:]))
        elif op == "nested":
            body.append("    let g%d: Int[][] = [%s, %s];" % (k, name, other))
            body.append("    let h%d: Int[][] = g%d;" % (k, k))
            body.append("    h%d[1] = h%d[1] + [5];" % (k, k))
            body.append('    show("%sa", g%d[1]);' % (tag, k))
            body.append('    show("%sb", h%d[1]);' % (tag, k))
            out.append(show(tag + "a", arrs[other]))
            out.append(show(tag + "b", arrs[other] + [5]))
        k += 1
    src = HEADER.format(kind="arrays", seed=seed, meta="all") + SHOW + \
        "\nfn main() -> Void {\n%s\n}\n" % "\n".join(body)
    return src, "".join(out)


# ---------------------------------------------------------------------------
# maps
# ---------------------------------------------------------------------------

def fmt_map(m, textkeys, textvals):
    """println(m): keys print quoted whatever their type (the runtime keeps an
    Int key's decimal text, D121; finding F3 asks whether that is intended)."""
    def f(v, t):
        return '"%s"' % v if t else str(v)
    return "{" + ", ".join("%s: %s" % (f(k, True), f(v, textvals)) for k, v in m.items()) + "}"


def gen_maps(seed, nops=30):
    rng = random.Random(seed)
    textkeys = rng.random() < 0.6
    body, out = [], []
    if textkeys:
        keys = ["ann", "bob", "cid", "dee", "eve", "a b", "K", "k", "été", ""]
        kty, vty = "Text", "Int"
        klit = tlit
        vals = lambda: rng.randint(-50, 50)
        vlit = str
    else:
        keys = [0, 1, -1, 7, 42, 1000, -999, 9223372036854775807, 3]
        kty, vty = "Int", "Text"
        klit = str
        vals = lambda: rng.choice(["one", "two", "", "x y", "ü"])
        vlit = tlit
    m = {}
    body.append("    let m: Map[%s, %s] = {};" % (kty, vty))
    for k in range(nops):
        op = rng.choice(["set", "set", "set", "remove", "get", "has", "in", "keys", "values", "len",
                         "print", "copy", "loopsum", "readd"])
        key = rng.choice(keys)
        tag = "q%d" % k
        if op == "set":
            v = vals()
            body.append("    m[%s] = %s;" % (klit(key), vlit(v)))
            m[key] = v
        elif op == "remove":
            body.append("    remove(m, %s);" % klit(key))
            m.pop(key, None)
        elif op == "readd":
            v = vals()
            body.append("    remove(m, %s);" % klit(key))
            body.append("    m[%s] = %s;" % (klit(key), vlit(v)))
            m.pop(key, None)
            m[key] = v
        elif op == "get":
            d = vals()
            got = m.get(key, d)
            body.append('    fx { println("%s=", get(m, %s, %s)); }' % (tag, klit(key), vlit(d)))
            out.append("%s=%s\n" % (tag, got))
        elif op == "has":
            body.append('    fx { println("%s=", has(m, %s)); }' % (tag, klit(key)))
            out.append("%s=%s\n" % (tag, btext(key in m)))
        elif op == "in":
            body.append('    fx { println("%s=", %s in m, " ", %s not in m); }' % (tag, klit(key), klit(key)))
            out.append("%s=%s %s\n" % (tag, btext(key in m), btext(key not in m)))
        elif op == "keys":
            body.append("    let ks%d: %s[] = keys(m);" % (k, kty))
            body.append('    fx { print("%s="); loop x in ks%d { print("<", x, ">"); } println(""); }' % (tag, k))
            out.append("%s=%s\n" % (tag, "".join("<%s>" % x for x in m)))
        elif op == "values":
            body.append("    let vs%d: %s[] = values(m);" % (k, vty))
            body.append('    fx { print("%s="); loop x in vs%d { print("<", x, ">"); } println(""); }' % (tag, k))
            out.append("%s=%s\n" % (tag, "".join("<%s>" % x for x in m.values())))
        elif op == "len":
            body.append('    fx { println("%s=", length(m)); }' % tag)
            out.append("%s=%d\n" % (tag, len(m)))
        elif op == "print":
            body.append('    fx { println(m); }')
            out.append(fmt_map(m, textkeys, not textkeys) + "\n")
        elif op == "copy":
            body.append("    let c%d: Map[%s, %s] = m;" % (k, kty, vty))
            nk = rng.choice(keys)
            nv = vals()
            body.append("    c%d[%s] = %s;" % (k, klit(nk), vlit(nv)))
            c = dict(m)
            c[nk] = nv
            body.append('    fx { println("%s=", c%d == m, " ", length(c%d), " ", length(m)); }' % (tag, k, k))
            out.append("%s=%s %d %d\n" % (tag, btext(c == m), len(c), len(m)))
        elif op == "loopsum":
            # the body writes the map: the loop walks a snapshot of the keys
            body.append("    let n%d: Int = 0;" % k)
            body.append("    loop x in m { n%d = n%d + 1; m[%s] = %s; }" % (k, k, klit(key), vlit(vals_fixed(textkeys))))
            n0 = len(m)
            if n0:  # an empty map's loop body never runs
                m[key] = vals_fixed(textkeys)
            body.append('    fx { println("%s=", n%d, " ", length(m)); }' % (tag, k))
            out.append("%s=%d %d\n" % (tag, n0, len(m)))
    body.append("    fx { println(m); }")
    out.append(fmt_map(m, textkeys, not textkeys) + "\n")
    src = HEADER.format(kind="maps", seed=seed, meta="all") + \
        "fn main() -> Void {\n%s\n}\n" % "\n".join(body)
    return src, "".join(out)


def vals_fixed(textkeys):
    return 5 if textkeys else "z"


NAMES = ["ann", "bo", "cy", "dee", "eve", "fay", "gus", "hal", "ivy", "jo", "zoë", "émile"]


def rreal(rng):
    return rng.choice([0.5, 1.25, 2.0, 3.75, 0.1, 10.0, 7.5, 0.3, 99.99, 1e-3])


class Item:
    def __init__(self, name, qty, price):
        self.name, self.qty, self.price, self.ok = name, qty, price, False

    def value(self):
        return float(self.qty) * self.price


def gen_records(seed, nops=26):
    rng = random.Random(seed)
    oneline = rng.random() < 0.5
    if oneline:
        head = ("type Item { name: Text; qty: Int; price: Real; ok: Bool = false; "
                "fn value() -> Real { ret real(self.qty) * self.price; } }\n")
    else:
        head = ("type Item {\n    name: Text;\n    qty: Int;\n    price: Real;\n    ok: Bool = false;\n"
                "    fn value() -> Real {\n        ret real(self.qty) * self.price;\n    }\n}\n")
    head += ("fn names(xs: Item[]) -> Text {\n    let out: Text = \"\";\n"
             "    loop it in xs { out = out + it.name + \",\"; }\n    ret out;\n}\n")
    body, out = [], []
    items = []
    body.append("    let items: Item[] = [];")
    for _ in range(rng.randint(3, 7)):
        it = Item(rng.choice(NAMES), rng.randint(-5, 30), rreal(rng))
        items.append(it)
        body.append('    items = items + [new Item { name: "%s", qty: %d, price: %r }];' % (it.name, it.qty, it.price))
    k = 0
    copies = 0
    while k < nops:
        n = len(items)
        op = rng.choice(["setqty", "addqty", "setok", "sortq", "sortpd", "sortname", "sum", "count",
                         "alias", "copyarr", "filter", "value", "max", "append", "sortchain"])
        tag = "r%d" % k
        if op in ("setqty", "addqty", "setok", "alias", "value") and n == 0:
            continue
        if op == "setqty":
            i, v = rng.randrange(n), rng.randint(-9, 40)
            body.append("    items[%d].qty = %d;" % (i, v))
            items[i].qty = v
            body.append('    fx { println("%s ", items[%d].qty); }' % (tag, i))
            out.append("%s %d\n" % (tag, v))
        elif op == "addqty":
            i, v = rng.randrange(n), rng.randint(-9, 9)
            body.append("    items[%d].qty += %d;" % (i, v))
            items[i].qty += v
            body.append('    fx { println("%s ", items[%d].qty); }' % (tag, i))
            out.append("%s %d\n" % (tag, items[i].qty))
        elif op == "setok":
            i = rng.randrange(n)
            body.append("    items[%d].ok = !items[%d].ok;" % (i, i))
            items[i].ok = not items[i].ok
            body.append('    fx { println("%s ", items[%d].ok); }' % (tag, i))
            out.append("%s %s\n" % (tag, btext(items[i].ok)))
        elif op in ("sortq", "sortpd", "sortname"):
            field, desc = {"sortq": ("qty", False), "sortpd": ("price", True), "sortname": ("name", False)}[op]
            fn = "sorted_by_desc" if desc else "sorted_by"
            body.append('    fx { println("%s ", names(%s(items, "%s"))); }' % (tag, fn, field))
            srt = sorted(items, key=lambda r: getattr(r, field), reverse=desc)
            out.append("%s %s\n" % (tag, "".join(r.name + "," for r in srt)))
        elif op == "sortchain":
            body.append('    fx { println("%s ", names(sorted_by(sorted_by_desc(items, "price"), "qty"))); }' % tag)
            srt = sorted(sorted(items, key=lambda r: r.price, reverse=True), key=lambda r: r.qty)
            out.append("%s %s\n" % (tag, "".join(r.name + "," for r in srt)))
        elif op == "sum":
            body.append("    let s%d: Int = 0;" % k)
            body.append("    loop it in items { s%d += it.qty; }" % k)
            body.append('    fx { println("%s ", s%d); }' % (tag, k))
            out.append("%s %d\n" % (tag, sum(r.qty for r in items)))
        elif op == "count":
            body.append("    let c%d: Int = 0;" % k)
            body.append("    loop i in 0..length(items) { if items[i].ok { c%d = c%d + 1; } }" % (k, k))
            body.append('    fx { println("%s ", c%d); }' % (tag, k))
            out.append("%s %d\n" % (tag, sum(1 for r in items if r.ok)))
        elif op == "alias":
            i, v = rng.randrange(n), rng.randint(0, 50)
            body.append("    let a%d: Item = items[%d];" % (k, i))
            body.append("    a%d.qty = %d;" % (k, v))
            items[i].qty = v
            body.append('    fx { println("%s ", items[%d].qty, " ", a%d.qty); }' % (tag, i, k))
            out.append("%s %d %d\n" % (tag, v, v))
        elif op == "copyarr":
            if n == 0 or copies > 1:
                continue
            copies += 1
            i, v = rng.randrange(n), rng.randint(0, 50)
            body.append("    let cp%d: Item[] = items;" % k)
            body.append("    cp%d[%d].qty = %d;" % (k, i, v))
            body.append('    cp%d = cp%d + [new Item { name: "new", qty: 1, price: 1.0 }];' % (k, k))
            items[i].qty = v
            body.append('    fx { println("%s ", items[%d].qty, " ", length(items), " ", length(cp%d)); }' % (tag, i, k))
            out.append("%s %d %d %d\n" % (tag, v, n, n + 1))
        elif op == "filter":
            t = rng.randint(-5, 25)
            body.append("    let f%d: Item[] = [];" % k)
            body.append("    loop it in items { if it.qty > %d { f%d = f%d + [it]; } }" % (t, k, k))
            body.append('    fx { println("%s ", names(f%d)); }' % (tag, k))
            out.append("%s %s\n" % (tag, "".join(r.name + "," for r in items if r.qty > t)))
        elif op == "value":
            i = rng.randrange(n)
            body.append('    fx { println("%s ", items[%d].value()); }' % (tag, i))
            out.append("%s %r\n" % (tag, items[i].value()))
        elif op == "max":
            if n == 0:
                continue
            body.append("    let best%d: Item = items[0];" % k)
            body.append("    loop it in items { if it.qty > best%d.qty { best%d = it; } }" % (k, k))
            best = items[0]
            for r in items:
                if r.qty > best.qty:
                    best = r
            body.append('    fx { println("%s ", best%d.name); }' % (tag, k))
            out.append("%s %s\n" % (tag, best.name))
        elif op == "append":
            it = Item(rng.choice(NAMES), rng.randint(-5, 30), rreal(rng))
            items.append(it)
            body.append('    items += [new Item { name: "%s", qty: %d, price: %r }];' % (it.name, it.qty, it.price))
            body.append('    fx { println("%s ", length(items)); }' % tag)
            out.append("%s %d\n" % (tag, len(items)))
        k += 1
    src = head + "fn main() -> Void {\n" + "\n".join(body) + "\n}\n"
    return ("// campaign: area=records oracle=out meta=all\n" + src, "".join(out))


TUPLE_FNS = [
    ("divmod", "(a: Int, b: Int) -> (Int, Int)", "ret (a div b, a % b);",
     lambda a, b: (tdiv(a, b), tmod(a, b)), "ii"),
    ("minmax", "(a: Int, b: Int) -> (Int, Int)", "ret (min(a, b), max(a, b));",
     lambda a, b: (min(a, b), max(a, b)), "ii"),
    ("sgn", "(a: Int, b: Int) -> (Text, Bool)",
     'if a < b { ret ("lt", true); } if a == b { ret ("eq", false); } ret ("gt", false);',
     lambda a, b: ("lt", True) if a < b else (("eq", False) if a == b else ("gt", False)), "tb"),
    ("half", "(a: Int, b: Int) -> (Real, Int)", "ret (real(a) / 2.0, b * 2);",
     lambda a, b: (a / 2.0, chk(b * 2)), "ri"),
]


def tshow(v, kind):
    if kind == "i":
        return str(v)
    if kind == "b":
        return btext(v)
    if kind == "r":
        return repr(float(v))
    return v


def gen_tuples(seed, ncalls=18):
    rng = random.Random(seed)
    fns = []
    for name, sig, bodytxt, model, kinds in TUPLE_FNS:
        layout = rng.choice(["one", "multi", "wrapped"])
        if layout == "one":
            fns.append("fn %s%s { %s }" % (name, sig, bodytxt))
        elif layout == "multi":
            fns.append("fn %s%s {\n    %s\n}" % (name, sig, bodytxt.replace("; ", ";\n    ")))
        else:
            params, ret = sig.split(" -> ")
            fns.append("fn %s%s\n        -> %s {\n    %s\n}" % (name, params.replace(", ", ",\n        "), ret, bodytxt))
    # a type whose method returns a tuple, in a random layout (D118)
    tl = rng.choice(["one", "multi", "margin"])
    if tl == "one":
        fns.append("type Pt { x: Int; y: Int; fn parts() -> (Int, Int) { ret (self.x + self.y, self.x - self.y); } }")
    elif tl == "multi":
        fns.append("type Pt {\n    x: Int;\n    y: Int;\n    fn parts() -> (Int, Int) {\n"
                   "        ret (self.x + self.y, self.x - self.y);\n    }\n}")
    else:
        fns.append("type Pt {\nx: Int;\ny: Int;\nfn parts() -> (Int, Int) { ret (self.x + self.y, self.x - self.y); }\n}")
    fns.append("fn fib(n: Int) -> (Int, Int) {\n    if n == 0 { ret (0, 1); }\n    let (a, b) = fib(n - 1);\n"
               "    ret (b, a + b);\n}")
    rng.shuffle(fns)
    body, out = [], []
    k = 0
    while k < ncalls:
        form = rng.choice(["destructure", "index", "annot", "annotwrap", "method", "fib", "chain"])
        tag = "t%d" % k
        if form in ("destructure", "index", "annot", "annotwrap", "chain"):
            name, sig, _, model, kinds = rng.choice(TUPLE_FNS)
            a, b = rng.randint(-40, 40), rng.randint(-9, 9)
            try:
                v = model(a, b)
            except Stop:
                continue
            ty = "(%s)" % ", ".join({"i": "Int", "t": "Text", "b": "Bool", "r": "Real"}[c] for c in kinds)
            if form == "destructure":
                body.append("    let (p%d, q%d) = %s(%d, %d);" % (k, k, name, a, b))
            elif form == "index":
                body.append("    let w%d = %s(%d, %d);" % (k, name, a, b))
                body.append("    let p%d = w%d.0;" % (k, k))
                body.append("    let q%d = w%d.1;" % (k, k))
            elif form == "annot":
                body.append("    let w%d: %s = %s(%d, %d);" % (k, ty, name, a, b))
                body.append("    let (p%d, q%d) = w%d;" % (k, k, k) if False else "    let p%d = w%d.0;\n    let q%d = w%d.1;" % (k, k, k, k))
            elif form == "annotwrap":
                body.append("    let w%d: %s = %s(%d, %d);" % (k, ty.replace(", ", ",\n            "), name, a, b))
                body.append("    let p%d = w%d.0;\n    let q%d = w%d.1;" % (k, k, k, k))
            else:  # chain: the first item fed back in
                if kinds[0] != "i":
                    continue
                try:
                    v2 = model(v[0], b)
                except Stop:
                    continue
                body.append("    let (x%d, y%d) = %s(%d, %d);" % (k, k, name, a, b))
                body.append("    let (p%d, q%d) = %s(x%d, %d);" % (k, k, name, k, b))
                v = v2
            body.append('    fx { println("%s ", p%d, " ", q%d); }' % (tag, k, k))
            out.append("%s %s %s\n" % (tag, tshow(v[0], kinds[0]), tshow(v[1], kinds[1])))
        elif form == "method":
            x, y = rng.randint(-50, 50), rng.randint(-50, 50)
            body.append("    let pt%d: Pt = new Pt { x: %d, y: %d };" % (k, x, y))
            body.append("    let (p%d, q%d) = pt%d.parts();" % (k, k, k))
            body.append('    fx { println("%s ", p%d, " ", q%d, " ", pt%d.parts().1); }' % (tag, k, k, k))
            out.append("%s %d %d %d\n" % (tag, x + y, x - y, x - y))
        else:
            n = rng.randint(0, 60)
            a, b = 0, 1
            for _ in range(n):
                a, b = b, a + b
            body.append("    let (p%d, q%d) = fib(%d);" % (k, k, n))
            body.append('    fx { println("%s ", p%d, " ", q%d); }' % (tag, k, k))
            out.append("%s %d %d\n" % (tag, a, b))
        k += 1
    src = "\n".join(fns) + "\nfn main() -> Void {\n" + "\n".join(body) + "\n}\n"
    return ("// campaign: area=tuples oracle=out meta=all\n" + src, "".join(out))


GENS = {"ints": gen_ints, "reals": gen_reals, "text": gen_text, "arrays": gen_arrays, "maps": gen_maps,
        "records": gen_records, "tuples": gen_tuples}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("kind", choices=sorted(GENS))
    ap.add_argument("seed", type=int)
    ap.add_argument("--count", type=int, default=1)
    ap.add_argument("--out", default=".")
    ap.add_argument("--prefix", default="")
    args = ap.parse_args()
    os.makedirs(args.out, exist_ok=True)
    for i in range(args.count):
        seed = args.seed + i
        src, exp = GENS[args.kind](seed)
        name = "%sgen_%s_%d" % (args.prefix, args.kind, seed)
        with open(os.path.join(args.out, name + ".aether"), "w", encoding="utf-8") as f:
            f.write(src)
        with open(os.path.join(args.out, name + ".out"), "w", encoding="utf-8") as f:
            f.write(exp)
        print(name)


if __name__ == "__main__":
    main()
