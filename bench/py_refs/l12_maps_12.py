vals = [100, 4, 200, 1, 3, 2, 52, 101, 50, 53, 102, 51, 99, 5, 54]
s = set(vals)
runs = []
for v in vals:
    if v - 1 not in s:
        w = v
        while w + 1 in s:
            w += 1
        runs.append((v, w))
best = None
for a, b in runs:
    L = b - a + 1
    if best is None or L > best[0] or (L == best[0] and a < best[1]):
        best = (L, a, b)
print(f"longest={best[0]} from {best[1]} to {best[2]}")
print(f"runs={len(runs)}")
