import sys
WS = " \t\r\n\f\v"
data = sys.stdin.read()
lines = data.split("\n")
revenue, units, counts, reasons = {}, {}, {}, {}
good = skipped = 0

def try_int(t):
    t = t.strip(WS)
    s = t[1:] if t[:1] in "+-" else t
    if s == "" or not all(c in "0123456789" for c in s):
        return 0, False
    return int(t), True

def try_real(t):
    t = t.strip(WS)
    try:
        v = float(t)
    except ValueError:
        return 0.0, False
    if v != v or v in (float("inf"), float("-inf")):
        return 0.0, False
    return v, True

for i in range(1, len(lines)):
    line = lines[i].strip(WS)
    if line == "" or line.startswith("#"):
        skipped += 1
        continue
    f = line.split(",")
    why = ""
    if len(f) != 4:
        why = "fields"
    else:
        region = f[0].strip(WS).lower()
        q, qok = try_int(f[2])
        p, pok = try_real(f[3])
        if region == "":
            why = "region"
        elif not qok or q < 0:
            why = "qty"
        elif not pok or p < 0.0:
            why = "price"
        else:
            revenue[region] = revenue.get(region, 0.0) + float(q) * p
            units[region] = units.get(region, 0) + q
            counts[region] = counts.get(region, 0) + 1
            good += 1
    if why:
        reasons[why] = reasons.get(why, 0) + 1

rs = [(k, revenue[k], units[k], counts[k]) for k in revenue]
rs.sort(key=lambda r: r[0])
rs.sort(key=lambda r: r[1], reverse=True)
total = 0.0
tunits = 0
for r in rs:
    total = total + r[1]
    tunits += r[2]
bad = sum(reasons.values())

def pad(s, w):
    return s + " " * (w - len(s))

def avg(rev, u):
    return "n/a" if u == 0 else "%.3f" % (rev / float(u))

print(pad("region", 8) + "%6s%11s%8s" % ("units", "revenue", "share") + "  avg")
for name, rev, u, n in rs:
    share = rev * 100.0 / total if total > 0.0 else 0.0
    print("%s%6d%11.2f%7.1f%%  %s (%d)" % (pad(name, 8), u, rev, share, avg(rev, u), n))
print("-" * 40)
print("%s%6d%11.2f" % (pad("total", 8), tunits, total))
print("good %d skipped %d bad %d" % (good, skipped, bad))
for k in sorted(reasons):
    print("  %s: %d" % (k, reasons[k]))
