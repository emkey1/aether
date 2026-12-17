import copy
def tally(pairs):
    m = {}
    for p in pairs:
        parts = p.split(":")
        a = parts[0]; b = parts[1] if len(parts) > 1 else ""
        m.setdefault(a, {})
        m[a][b] = m[a].get(b, 0) + 1
    return m
def total(m): return sum(sum(v.values()) for v in m.values())
def show(v):
    if isinstance(v, dict): return "{" + ", ".join('"%s": %s' % (k, show(x)) for k, x in v.items()) + "}"
    return str(v)
b = lambda v: "true" if v else "false"
m = tally("x:a y:b x:a x:c z y:b x:a".split(" "))
snap = copy.deepcopy(m)
m["x"]["a"] *= 10
m["y"]["d"] = 7
other = tally("y:b z x:c x:a x:a y:b x:a".split(" "))
ghost = m.get("q", {})
all_ne = all(len(m[a]) > 0 for a in m)
any_b = any("b" in snap[a] for a in snap)
all_small = all(all(v < 10 for v in m[a].values()) for a in sorted(m))
print(show(m)); print(show(snap))
print(b(snap == other), b(snap == m), total(snap), total(m), len(ghost))
print(b(all_ne), b(any_b), b(all_small), b("z" in m), b("" in m["z"]), m["x"].get("zz", -1))
print("".join(a + "=" + "".join("%s:%d," % (k, m[a][k]) for k in sorted(m[a], reverse=True)) + " " for a in sorted(m)))
del m["x"]["a"]
print(len(m["x"]), b("a" in m["x"]), show(m))
