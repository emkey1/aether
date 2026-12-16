g = [["."] * 8 for _ in range(5)]
def paint(r0, r1, c0, c1, ch):
    for r in range(r0, r1 + 1):
        for c in range(c0, c1 + 1):
            g[r][c] = ch
paint(0, 1, 0, 3, "#"); paint(2, 4, 2, 6, "*"); paint(1, 3, 5, 7, "+")
for row in g: print("".join(row))
flat = [c for row in g for c in row]
print(" ".join(f"{ch}={flat.count(ch)}" for ch in ".#*+"))
