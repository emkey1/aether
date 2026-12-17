import sys, bisect
def try_int(t):
    s = t.strip(); b = s[1:] if s[:1] in "+-" else s
    if not b or not all(c in "0123456789" for c in b): return 0, False
    return int(s), True
spans = []; queries = []; bad = rev = 0
for line in sys.stdin.read().split("\n"):
    if line.strip(" \t\r\n\f\v") == "": continue
    if line.startswith("?"):
        for q in line[1:].strip(" \t\r\n\f\v").split(" "):
            v, ok = try_int(q)
            if ok: queries.append(v)
        continue
    t = line.strip(" \t\r\n\f\v").replace("..", " ").replace(",", " ")
    parts = [p for p in t.split(" ") if p != ""]
    lo, hi = 1, 0
    if len(parts) == 2:
        a, aok = try_int(parts[0]); b, bok = try_int(parts[1])
        if aok and bok: lo, hi = a, b
    if lo > hi:
        if lo == 1 and hi == 0: bad += 1
        else: rev += 1
    else: spans.append([lo, hi])
o = sorted(spans, key=lambda s: s[1], reverse=True)
o = sorted(o, key=lambda s: s[0])
merged = []
for lo, hi in o:
    if merged and lo <= merged[-1][1] + 1: merged[-1][1] = max(merged[-1][1], hi)
    else: merged.append([lo, hi])
covered = 0; best = 0
for i, (lo, hi) in enumerate(merged):
    covered += hi - lo + 1
    if hi - lo + 1 > merged[best][1] - merged[best][0] + 1: best = i
starts = [m[0] for m in merged]
print("spans %d bad %d reversed %d" % (len(spans), bad, rev))
print("sorted:" + "".join(" [%d,%d]" % (a, b) for a, b in o))
print("merged:" + "".join(" [%d,%d]" % (a, b) for a, b in merged))
print("gaps:" + "".join(" (%d..%d)" % (merged[i - 1][1] + 1, merged[i][0] - 1) for i in range(1, len(merged))))
if merged: print("covered %d longest [%d,%d]" % (covered, merged[best][0], merged[best][1]))
for q in queries:
    k = bisect.bisect_left(starts, q + 1) - 1
    inside = k >= 0 and q <= merged[k][1]
    print("? %d -> %s" % (q, "in [%d,%d]" % (merged[k][0], merged[k][1]) if inside else "outside"))
