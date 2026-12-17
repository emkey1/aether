import sys
def try_int(t):
    s = t.strip(); b = s[1:] if s[:1] in "+-" else s
    if not b or not all(c in "0123456789" for c in b): return 0, False
    return int(s), True
scores = []; bad = oor = 0
for line in sys.stdin.read().split("\n"):
    for tok in line.replace(",", " ").split(" "):
        if tok == "": continue
        v, ok = try_int(tok)
        if not ok: bad += 1
        elif v < 0 or v > 100: oor += 1
        else: scores.append(v)
n = len(scores)
print("scores %d bad %d out of range %d" % (n, bad, oor))
if n:
    buckets = [0] * 10
    for s in scores: buckets[min(s // 10, 9)] += 1
    peak = max(buckets)
    ss = sorted(scores)
    median = float(ss[n // 2]) if n % 2 == 1 else (ss[n // 2 - 1] + ss[n // 2]) / 2
    freq = [0] * 101
    for s in scores: freq[s] += 1
    mode = freq.index(max(freq))
    def label(b):
        lo = str(b * 10); hi = str(100 if b == 9 else b * 10 + 9)
        return " " * (3 - len(lo)) + lo + "-" + hi + " " * (3 - len(hi))
    for b in range(10):
        w = (buckets[b] * 30 + peak - 1) // peak
        pct = buckets[b] * 100.0 / n
        print("%s |%s%s|%3d%6.1f%%" % (label(b), "#" * w, " " * (30 - w), buckets[b], pct))
    print("mean %.2f median %r mode %d (x%d)" % (sum(scores) / n, median, mode, freq[mode]))
    print("min %d max %d range %d" % (ss[0], ss[-1], ss[-1] - ss[0]))
