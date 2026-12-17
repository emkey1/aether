import bisect
def rot(xs, k):
    n = len(xs)
    if n == 0: return xs
    s = k % n
    return xs[s:] + xs[:s]
def rt(x): return repr(float(x))
si = lambda xs: "[" + ",".join(str(x) for x in xs) + "]"
sr = lambda xs: "[" + ",".join(rt(x) for x in xs) + "]"
st = lambda xs: "[" + ",".join(xs) + "]"
b = lambda v: "true" if v else "false"
def uniq(xs):
    out = []
    for x in xs:
        if x not in out: out.append(x)
    return out
def bsearch(xs, v):
    i = bisect.bisect_left(xs, v)
    return i if i < len(xs) and xs[i] == v else -1
def idx(xs, v):
    for i, x in enumerate(xs):
        if x == v: return i
    return -1
IS = [5, -3, 9, -3, 0, 12]
RS = [0.1, 0.2, 0.3, -0.0, 2.5, 0.0]
TS = ["pear", "Zeta", "alpha", "Ålborg", "pear", ""]
iso, rso, tso = sorted(IS), sorted(RS), sorted(TS)
print(si(rot(IS, 2)), si(rot(IS, -1)), si(rot(IS, 13)), si(rot([], 3)))
print(sr(rot(RS, 2)), sr(rot(RS, -7)), sr(rot([], -1)))
print(st(rot(TS, 1)), st(rot(TS, -6)), st(rot([], 0)))
s = 0.0
for x in RS: s += x
print(sum(IS), rt(s), 0, rt(0.0))
print(min(IS), max(IS), rt(min(RS)), rt(max(RS)), "[" + min(TS) + "]", max(TS))
print(si(iso), si(sorted(IS, reverse=True)), si(uniq(IS)), si(IS[::-1]))
print(sr(rso), sr(uniq(RS)), sr(RS[::-1]))
print(st(tso), st(sorted(TS, reverse=True)), st(uniq(TS)), st(TS[::-1]))
print(idx(IS, -3), IS.count(-3), b(7 in IS), idx(RS, 0.0), RS.count(0.0), idx(TS, "pear"), TS.count(""), b("Zeta" in TS))
print(bsearch(iso, -3), bsearch(iso, 4), bisect.bisect_left(iso, 4), bisect.bisect_left(iso, 100), 0)
print(bsearch(rso, 2.5), bisect.bisect_left(rso, 0.15), bsearch(tso, "pear"), bisect.bisect_left(tso, "b"), bisect.bisect_left(tso, ""))
