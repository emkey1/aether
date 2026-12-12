r = [12, -3, 7, 12, 0, -3, 7, 7, 25, -3, 12, 8]
c = {}
for v in r:
    c[v] = c.get(v, 0) + 1
print(f"distinct={len(c)}")
best = None
for v in sorted(c):
    if best is None or c[v] > c[best]:
        best = v
print(f"mode={best} x{c[best]}")
print("singles: " + " ".join(str(v) for v in c if c[v] == 1))
