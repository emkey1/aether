log = [7, 3, 7, 12, 3, 9, 12, 7, 1, 9, 3]
c = {}
for u in log:
    c[u] = c.get(u, 0) + 1
print("visitors: " + " ".join(map(str, c)))
print(f"unique={len(c)}")
print("repeat visitors: " + " ".join(str(u) for u in c if c[u] > 1))
best = None
for u in c:
    if best is None or c[u] > c[best]:
        best = u
print(f"busiest: {best} ({c[best]})")
