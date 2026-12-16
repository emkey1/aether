import re, sys
def try_parse_int(t):
    s = t.strip(" ")
    if not re.fullmatch(r"[+-]?[0-9]+", s):
        return 0, False
    v = int(s)
    if v < -2**63 or v > 2**63 - 1:
        return 0, False
    return v, True
data = sys.stdin.read()
nl = data.find("\n")
header, rest = (data[:nl], data[nl + 1:]) if nl >= 0 else (data, "")
parts = rest.split("\n")
bad = total = blank = 0
for line in parts:
    if line == "":
        blank += 1
        continue
    n, ok = try_parse_int(line)
    if ok:
        total += n
        assert -2**63 <= total < 2**63
    else:
        bad += 1
        print("rejected [%s] %d" % (line, len(line)))
print("%s: pieces %d blank %d sum %d bad %d" % (header, len(parts), blank, total, bad))
