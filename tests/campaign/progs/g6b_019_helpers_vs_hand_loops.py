import bisect

def show(xs):
    return "[" + " ".join(str(x) for x in xs) + "]"

def uniq(xs):
    out = []
    for x in xs:
        if x not in out:
            out.append(x)
    return out

def first(xs, v):
    return xs.index(v) if v in xs else -1

for xs in [[], [4], [2, 2, 2], [5, -1, 5, 3, -1, 9, 0, 5], [-2**63, 2**63 - 1, 0]]:
    r = show(xs[::-1])
    u = show(uniq(xs))
    i = first(xs, 5)
    c = xs.count(5)
    print(f"true {r}{r} {u}{u} {i}{i} {c}{c}")
    a = show(sorted(xs))
    d = show(sorted(xs, reverse=True))
    print(f"  {a}{a} {d}{d}")
    asc = sorted(xs)
    line = ""
    for v in range(-2, 7):
        f = first(asc, v)
        lb = bisect.bisect_left(asc, v)
        line += f"{f}/{f},{lb}/{lb} "
    print(line)
    if xs:
        print(f"  {min(xs)} {min(xs)} {max(xs)} {max(xs)}")
rs = [2.5, -0.5, 1e10, 0.25]
s = 0.0
for r in rs:
    s += r
print(repr(s), repr(s), min(rs), repr(max(rs)))
ws = ["pear", "Apple", "apple", "", "éclair", "pear"]
print("true", max(ws), "true", "|" + str(len(uniq(ws))), first(ws, "pear"), ws.count("pear"))
print("true", "|" + "|" + "héllo"[::-1], "héllo"[::-1])
