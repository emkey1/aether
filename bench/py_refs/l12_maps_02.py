sizes = [120, 4580, 130, 199, 87, 4510, 25000, 99, 4599, 610, 25012, 101]
h = {}
for s in sizes:
    low = s // 100 * 100
    h[low] = h.get(low, 0) + 1
for low in sorted(h):
    c = h[low]
    print(f"{low}-{low + 99}: {c} {'*' * c}")
print(f"buckets={len(h)}")
best = None
for low in sorted(h):
    if best is None or h[low] > h[best]:
        best = low
print(f"largest bucket: {best}")
