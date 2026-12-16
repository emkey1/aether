from itertools import combinations
vals = [2, 3, 5, 7, 8, 10]
res = []
for r in range(1, len(vals) + 1):
    for c in combinations(vals, r):
        if sum(c) == 15: res.append(sorted(c))
res.sort()
print(f"subsets summing to 15: {len(res)}")
for s in res: print(" + ".join(map(str, s)))
