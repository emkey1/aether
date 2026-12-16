inf = float("inf")
xs = [0.0, -0.0, 2.5, -inf, 0.0, -1.5, inf, -0.0, 2.5, 1e-300, -1e-300]
names = list("abcdefghijk")
items = list(zip(names, xs))
print("".join(repr(x) + " " for x in sorted(xs)))
print("".join(repr(x) + " " for x in sorted(xs, reverse=True)))
print("".join("%s=%r " % it for it in sorted(items, key=lambda it: it[1])))
print("".join("%s=%r " % it for it in sorted(items, key=lambda it: it[1], reverse=True)))
u = []
for x in xs:
    if not any(x == y for y in u):
        u.append(x)
print("".join(repr(x) + " " for x in u))

def index_of(v):
    for i, x in enumerate(xs):
        if x == v:
            return i
    return -1

def count(v):
    return sum(1 for x in xs if x == v)

print(index_of(-0.0), index_of(1e-300), count(0.0), count(2.5), "true", index_of(3.0))
