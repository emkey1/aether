def tdiv(a, b):
    q = abs(a) // abs(b)
    return q if (a >= 0) == (b >= 0) else -q
def tmod(a, b): return a - b * tdiv(a, b)
def skip(s, p):
    while p < len(s) and s[p] == " ": p += 1
    return p
def num(s, pos):
    p = skip(s, pos); v = 0
    while p < len(s) and s[p].isdigit():
        v = v * 10 + ord(s[p]) - 48; p += 1
    return v, p
def factor(s, pos):
    p = skip(s, pos)
    if p < len(s) and s[p] == "(":
        v, q = expr(s, p + 1)
        return v, skip(s, q) + 1
    if p < len(s) and s[p] == "-":
        v, q = factor(s, p + 1)
        return -v, q
    return num(s, p)
def term(s, pos):
    acc, p = factor(s, pos); p = skip(s, p)
    while p < len(s) and s[p] in "*/%":
        op = s[p]
        rhs, q = factor(s, p + 1)
        if op == "*": acc *= rhs
        if op == "/": acc = tdiv(acc, rhs)
        if op == "%": acc = tmod(acc, rhs)
        p = skip(s, q)
    return acc, p
def expr(s, pos):
    acc, p = term(s, pos); p = skip(s, p)
    while p < len(s) and s[p] in "+-":
        neg = s[p] == "-"
        rhs, q = term(s, p + 1)
        acc = acc - rhs if neg else acc + rhs
        p = skip(s, q)
    return acc, p
cases = ["1 + 2 * 3", "(1+2)*3", "  -(-4) - -3", "100 / 7 % 4", "-7 / 2", "-7 % 3",
         "2*(3+(4-1))*-1", "", "42", "9223372036854775807 - 1", "((((5))))",
         "7 - 2 - 1", "8 / 2 / 2", "1 +", "3 3"]
for c in cases:
    v, end = expr(c, 0)
    print("[%s] = %d @%d/%d" % (c, v, end, len(c)))
