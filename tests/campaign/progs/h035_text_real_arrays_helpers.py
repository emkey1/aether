import bisect
def b(x): return "true" if x else "false"
rs = [2.5, -1.0, 2.5, 0.1, 1e10, -0.0, 0.0]
ts = ["b", "a", "b", "c", "a"]
tot = 0.0
for x in rs: tot += x
print(repr(tot), repr(min(rs)), repr(max(rs)), rs.count(2.5), rs.index(0.1), b(0.0 in rs))
s = sorted(rs)
print("".join(repr(x) + " " for x in s))
u = []
for x in rs:
    if x not in u: u.append(x)
print(len(u), s.index(2.5), bisect.bisect_left(s, 0.05))
st = sorted(dict.fromkeys(ts))
print(",".join(st), st.index("c"), bisect.bisect_left(st, "bb"), "".join(reversed(ts)))
t = 0.0
for x in [0.1, 0.2, 0.3]: t += x
print(b(t == 0.6000000000000001))
