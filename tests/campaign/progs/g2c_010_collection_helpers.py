import bisect
xs = [3, -1, 3, 2**63 - 1, -2**63, 0, 3]
ts = ["b", "B", "é", "a", "", "ab", "Z", "b"]
rs = [2.5, -0.5, 1e-300, 1e300, 0.1]
B = lambda v: "true" if v else "false"
def uniq(a):
    out = []
    for v in a:
        if v not in out:
            out.append(v)
    return out
s = sorted(xs)
st = sorted(ts)
print("sorted:" + "".join(" %d" % v for v in s))
print("desc:" + "".join(" [%s]" % v for v in sorted(ts, reverse=True)))
print("rev:" + "".join(" " + repr(v) for v in reversed(rs)))
print("uniq:" + "".join(" %d" % v for v in uniq(xs)))
print(min(xs), max(xs), "[%s]" % min(ts), max(ts), repr(min(rs)), repr(max(rs)), 42, 42)
print(42, 0, repr(0.0), repr(sum(rs)), 0, 0, 0)
print(xs.count(3), xs.index(3), ts.index("é"), B("" in ts), ts.count("b"), -1, "false")
def bs(a, v):
    i = bisect.bisect_left(a, v)
    return i if i < len(a) and a[i] == v else -1
print(bs(s, 3), bs(s, 2), bisect.bisect_left(s, 4), bisect.bisect_left(s, -2**63), bisect.bisect_left(s, 2**63 - 1), 0, -1)
print(bs(st, "b"), bisect.bisect_left(st, "aa"), bisect.bisect_left(st, "zz"), "héllo"[::-1], "[]", 3, len(xs))
