people = [("Ines", 1994), ("Tom", 1988), ("Ravi", 1994), ("Mei", 2001), ("Olga", 1988), ("Sam", 1979), ("Lena", 2001), ("Kofi", 1994), ("Ada", 1988)]
g = {}
for n, y in people:
    g.setdefault(y, []).append(n)
for y in sorted(g):
    print(f"{y} ({len(g[y])}): {' '.join(g[y])}")
best = None
for y in sorted(g):
    if best is None or len(g[y]) > len(g[best]):
        best = y
print(f"most common year: {best}")
