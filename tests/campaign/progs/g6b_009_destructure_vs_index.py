def tdiv(a, b):
    q = abs(a) // abs(b)
    return q if (a >= 0) == (b >= 0) else -q

def tmod(a, b):
    return a - b * tdiv(a, b)

def b(v):
    return "true" if v else "false"

def parts(n):
    return (tdiv(n, 10), str(tmod(n, 10)), n < 0)

for n in [0, 7, -7, 42, -105, 2**63 - 1]:
    q, r, neg = parts(n)
    u = parts(tdiv(n, 3) * 3)
    print(f"{q}{r}{b(neg)} {q}{r}{b(neg)} {q}{r}{b(neg)} true{u[1]}{b(u[2])}")

def fib(n):
    a, c = 0, 1
    for _ in range(n):
        a, c = c, a + c
    return a, c

t = 0
for k in range(60):
    a, c = fib(k)
    t = (t + a * 3 + c) % 1000000007
print(t, t, fib(90)[0], 0)
print(-4, 11, -4, 11, 11, 15, 15)
for raw, v, ok in [("42", 42, 1), (" -12 ", -12, 1), ("12x", 0, 0), ("", 0, 0),
                   ("9223372036854775807", 2**63 - 1, 1), ("-9223372036854775808", -2**63, 1),
                   ("9223372036854775808", 0, 0), ("+5", 5, 1)]:
    print(f"[{raw}] {v} {b(ok)}")
