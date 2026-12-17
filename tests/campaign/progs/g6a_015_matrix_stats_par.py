import sys, math
rows = []; width = -1; skipped = 0
for line in sys.stdin.read().split("\n"):
    vals = []; good = True
    for tok in line.replace("\t", " ").split(" "):
        if tok != "":
            try:
                v = float(tok)
                if v != v or abs(v) == float("inf"): raise ValueError
                vals.append(v)
            except ValueError:
                good = False
    if not vals and good: continue
    if width < 0 and good: width = len(vals)
    if not good or len(vals) != width:
        skipped += 1; print("skip: [%s]" % line)
    else:
        rows.append(vals)
print("rows %d cols %d skipped %d" % (len(rows), width, skipped))
for i, vals in enumerate(rows):
    s = 0.0
    for v in vals: s = s + v
    mean = s / float(len(vals))
    acc = 0.0
    for v in vals: acc = acc + (v - mean) * (v - mean)
    sd = math.sqrt(acc / float(len(vals)))
    print("row %d: sum=%r mean=%9.3f lo=%r hi=%r sd=%.4f" % (i, s, mean, min(vals), max(vals), sd))
if rows:
    out = "col means:"
    for c in range(width):
        s = 0.0
        for r in rows: s = s + r[c]
        out += " %.3f" % (s / float(len(rows)))
    print(out)
