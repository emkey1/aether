words = ["kiwi", "fig", "banana", "plum", "apple", "pear", "cherry", "date", "lime"]
m = {}
for w in words:
    m[w] = len(w)
inv = {}
for w, n in m.items():
    inv.setdefault(n, []).append(w)
for n in sorted(inv):
    print(f"{n}: {', '.join(inv[n])}")
print(f"longest={', '.join(inv[max(inv)])}")
