import sys
lines = sys.stdin.read().split("\n")

def tdiv(a, b):
    q = abs(a) // abs(b)
    return q if (a >= 0) == (b >= 0) else -q

def tmod(a, b):
    return a - b * tdiv(a, b)

class P:
    def __init__(self):
        self.toks = []; self.pos = 0; self.err = ""
    def peek(self):
        return self.toks[self.pos] if self.pos < len(self.toks) else ""
    def fail(self, m):
        if self.err == "": self.err = m
        return 0
    def expr(self):
        acc = self.term()
        while self.err == "" and self.peek() in ("+", "-"):
            op = self.peek(); self.pos += 1
            rhs = self.term()
            acc = acc + rhs if op == "+" else acc - rhs
        return acc
    def term(self):
        acc = self.factor()
        while self.err == "" and self.peek() in ("*", "/", "%"):
            op = self.peek(); self.pos += 1
            rhs = self.factor()
            if self.err != "": return 0
            if op == "*": acc = acc * rhs
            elif rhs == 0: return self.fail("division by zero")
            elif op == "/": acc = tdiv(acc, rhs)
            else: acc = tmod(acc, rhs)
        return acc
    def factor(self):
        t = self.peek()
        if t == "": return self.fail("unexpected end")
        if t == "-":
            self.pos += 1
            return -self.factor()
        if t == "(":
            self.pos += 1
            v = self.expr()
            if self.err != "": return 0
            if self.peek() != ")": return self.fail("expected ')'")
            self.pos += 1
            return v
        if not t.isdigit(): return self.fail("unexpected token '" + t + "'")
        self.pos += 1
        return int(t)

def tokenize(s, p):
    i = 0
    while i < len(s):
        c = s[i]
        if c in " \t\r\n\f\v": i += 1
        elif c.isdigit():
            j = i
            while j < len(s) and s[j].isdigit(): j += 1
            p.toks.append(s[i:j]); i = j
        elif c in "+-*/%()":
            p.toks.append(c); i += 1
        else:
            p.err = "bad character '%s' at %d" % (c, i)
            return

n = 0
for line in lines:
    if line == ".": break
    n += 1
    p = P()
    tokenize(line, p)
    if not p.toks and p.err == "":
        print("%d: (empty)" % n); continue
    v = 0
    if p.err == "": v = p.expr()
    if p.err == "" and p.pos < len(p.toks):
        p.err = "unexpected token '" + p.toks[p.pos] + "'"
    print("%d: %d" % (n, v) if p.err == "" else "%d: error: %s" % (n, p.err))
