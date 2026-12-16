m = {501: 12, 37: 5, 1200: 8, 88: 3}
for sku, d in [(37, -5), (88, 4), (900, 6), (1200, -2), (37, 9), (501, -12), (64, 1)]:
    if sku in m:
        m[sku] += d
    else:
        m[sku] = d
    if m[sku] == 0:
        del m[sku]
print("insertion order: " + " ".join(map(str, m.keys())))
print("ascending: " + " ".join(map(str, sorted(m))))
for k in sorted(m):
    print(f"{k}={m[k]}")
print(f"total={sum(m.values())}")
