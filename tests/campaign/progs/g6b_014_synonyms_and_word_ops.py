import math
words = ["", "a", "A", "ab", "abc", "héllo", "  pad  ", "MiXeD 42!"]

def up(s):
    return "".join(c.upper() if "a" <= c <= "z" else c for c in s)

print("".join(f"[{up(a)}|{a.strip()}] " for a in words))
p = ",a,,b c,".split(",")
print("true", len(p), "/".join(p), "true", 1)

def b(v):
    return "true" if v else "false"

print("".join(f"{int(r)} " for r in [2.7, -2.7, 0.5, -0.5, 0.0, 1e15, -123456.999]))
print("".join(f"{float(n)!r}:{b(n != 0)} " for n in [0, 1, -1, 7, -2**63]))
print(1024, 1024, 0.25, 0.25, "true")
for r in [0.1 + 0.2, 2.5, 100.0, 1e20, 1e16, 1e15, 1e-7, 0.000123, 123456789.125, -3.0]:
    print(repr(r), repr(r), repr(r))
print("0 -5 9223372036854775807 ")
for r in [2.675, 2.665, 0.125, -0.4, 1.005, 999.9951, 3.14159]:
    print(f"{r:.2f}|{r:.2f}|{r:.2f}|{r:.6f}|{r:.6f}|{r:.0f}|{r:.0f}")

out = ""
for a in (False, True):
    for bb in (False, True):
        for c in (False, True):
            w = (not a and bb) or (c and not bb)
            w2 = a or (bb and c)
            x = a ^ bb ^ c
            out += b(w) * 2 + b(w2) * 2 + b(x) * 2 + " "
print(out)

def tmod(n, d):
    q = abs(n) // abs(d)
    if (n < 0) != (d < 0):
        q = -q
    return n - d * q

for n in [-7, -1, 0, 1, 6, 255, -2**63, 2**63 - 1]:
    z = b(n == 0)
    line = f"{z}{z}{z} {~n} {~n} "
    for d in [3, -3, 1, 7]:
        m = tmod(n, d)
        line += f"{m},{m};"
    print(line)
print(6 ^ 3, 6 ^ 3, (12 & 10) ^ 1, (12 & 10) ^ 1, (5 % 3) * 2, (5 % 3) * 2)
# a decided `and`/`or` skips its right side: one call each in r1..r4; `&`/`|` call both
print("false" * 2 + "true" * 2 + "false" + "true", 2, 2, 4)
