def b(x): return "true" if x else "false"
by = {}
for row in "eng:ann:3,eng:bob:5,ops:cy:2,eng:ann:4,ops:dee:1,hr:ann:9".split(","):
    f = row.split(":")
    by.setdefault(f[0], {})
    by[f[0]][f[1]] = by[f[0]].get(f[1], 0) + int(f[2])
lists = {"a": [1]}
lists["a"] = lists["a"] + [2, 3]
lists["b"] = []
lists["a"][0] = 10
ids = {}
for i in range(6):
    k = i % 3 - 1 if i % 3 - 1 >= 0 or True else 0
    k = (i % 3) - 1
    ids.setdefault(k, []).append(str(i))
for d in by:
    print(d + ":" + "".join(" %s=%d" % (n, v) for n, v in by[d].items()))
def fmt(v):
    if isinstance(v, dict):
        return "{" + ", ".join('"%s": %s' % (k, fmt(x)) for k, x in v.items()) + "}"
    if isinstance(v, list):
        return "[" + ", ".join(fmt(x) for x in v) + "]"
    if isinstance(v, str):
        return '"%s"' % v
    return str(v)
print(fmt(by), len(by["eng"]))
print(fmt(lists), sum(lists["a"]), len(lists["b"]))
for k in ids: print(k, "->", "/".join(ids[k]))
print(by["ops"].get("zz", -1), b("eng" in by), b("xx" not in by))
