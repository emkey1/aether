import re, sys
# try_parse_int per full:1212-1219: surrounding spaces, one sign, ASCII digits, Int range.
def try_parse_int(t):
    s = t.strip(" ")
    if not re.fullmatch(r"[+-]?[0-9]+", s):
        return 0, False
    v = int(s)
    if v < -2**63 or v > 2**63 - 1:
        return 0, False
    return v, True
bad = 0
total = 0
xs = sys.argv[1:]
for a in xs:
    n, ok = try_parse_int(a)
    if ok:
        if n < 0 and total < -(2**63 - 1) - n:
            total = 0
        total += n
    else:
        bad += 1
    print(a, "->", n, "true" if ok else "false")
print("count", len(xs), "sum", total, "bad", bad)
