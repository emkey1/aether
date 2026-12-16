mx, mn, p53 = 2**63 - 1, -2**63, 9007199254740993
r = repr
f = float
print(r(f(p53)), r(f(p53)), r(p53 * 1.0), r(p53 + 0.0), r(f(p53) * 1.0), "true" if f(p53) == f(p53 - 1) else "false")
print(r(f(mx)), r(mx + 0.5), r(mn * 1.0), r(mn / -1), r(mx / mx), r(mn / 2), r(mx / -1))
print(r(0 / -5), r(-0 / 5), r(7 / -2), r(-7 / 2), r(1 / 3), r(2 / 3), r(1 / 1024))
print(r(f(-0)), r(f(0) * -1.0), r(p53 - 1.0), r((p53 + 2) * 1.0), r(f(p53 + 4)), r(4611686018427387903 * 2.0))
# every quotient above is one where Int / Int equals float(a) / float(b)
for a, b in [(mn, -1), (mx, mx), (mn, 2), (mx, -1)]:
    assert a / b == f(a) / f(b), (a, b)
