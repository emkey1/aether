def comps(n):
    if n == 0: return [[]]
    res = []
    for p in (1, 2, 3):
        if p <= n:
            for rest in comps(n - p): res.append([p] + rest)
    return res
c = comps(5)
print(f"compositions of 5 with parts 1..3: {len(c)}")
k = 0
for x in c:
    if len(x) <= 3:
        print("+".join(map(str, x))); k += 1
print(f"with at most 3 parts: {k}")
print("counts 1..8: " + " ".join(str(len(comps(n))) for n in range(1, 9)))
