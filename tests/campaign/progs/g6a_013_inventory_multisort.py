import sys, bisect
def try_int(t):
    s = t.strip(); b = s[1:] if s[:1] in "+-" else s
    if not b or not all(c in "0123456789" for c in b): return 0, False
    return int(s), True
def try_real(t):
    try: v = float(t.strip())
    except ValueError: return 0.0, False
    if v != v or abs(v) == float("inf"): return 0.0, False
    return v, True
items = []; rejected = []
for line in sys.stdin.read().split("\n"):
    if line == "": continue
    f = line.split("|")
    if len(f) != 4: rejected.append(line); continue
    p, pok = try_real(f[2]); q, qok = try_int(f[3])
    if not pok or not qok or f[0] == "": rejected.append(line)
    else: items.append((f[0], f[1], p, q))
o = sorted(items, key=lambda r: r[0])
o = sorted(o, key=lambda r: r[2], reverse=True)
o = sorted(o, key=lambda r: r[1])
grand = 0.0
for it in items: grand = grand + it[2] * float(it[3])
prices = [it[2] for it in items]
uniq = []
for p in prices:
    if p not in uniq: uniq.append(p)
distinct = sorted(uniq)
def r(x): return repr(x)
cat = None; sub = 0.0
for i, it in enumerate(o):
    if it[1] != cat:
        cat = it[1]; sub = 0.0; print("[%s]" % cat)
    value = it[2] * float(it[3]); sub = sub + value
    print("  %s%s%9.2f x%4d =%10.2f" % (it[0], "." * (10 - len(it[0])), it[2], it[3], value))
    if i == len(o) - 1 or o[i + 1][1] != cat:
        share = "-" if grand == 0.0 else "%.1f%%" % (sub * 100.0 / grand)
        print("  subtotal%24.2f (%s)" % (sub, share))
print("grand %.2f items %d rejected %d" % (grand, len(items), len(rejected)))
for x in rejected: print("  rejected: " + x)
print("distinct prices:" + "".join(" " + r(p) for p in distinct))
bs = bisect.bisect_left(distinct, 4.5)
bs = bs if bs < len(distinct) and distinct[bs] == 4.5 else -1
print("top price %s index of 4.5: %d lower_bound 3.0: %d" % (r(sorted(prices, reverse=True)[0]), bs, bisect.bisect_left(distinct, 3.0)))
