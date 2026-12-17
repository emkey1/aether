import sys
raw = sys.stdin.read().split("\n")
gens = int(raw[0])
rows_text = [t for t in raw[1:] if t != ""]
cols = max(len(t) for t in rows_text)
rows = len(rows_text)
grid = [[1 if c < len(t) and t[c] == "#" else 0 for c in range(cols)] for t in rows_text]

def step(g):
    R, C = len(g), len(g[0])
    nx = [[0] * C for _ in range(R)]
    for r in range(R):
        for c in range(C):
            n = 0
            for dr in (-1, 0, 1):
                for dc in (-1, 0, 1):
                    if dr or dc:
                        n += g[(r + dr) % R][(c + dc) % C]
            if n == 3 or (n == 2 and g[r][c] == 1):
                nx[r][c] = 1
    return nx

def pop(g):
    return sum(sum(r) for r in g)

history = [grid]
period = 0
print("gen 0:", pop(grid))
for gen in range(1, gens + 1):
    grid = step(grid)
    out = "gen %d: %d" % (gen, pop(grid))
    if period == 0:
        for back in range(len(history)):
            if period == 0 and history[back] == grid:
                period = gen - back
                out += " (repeats gen %d)" % back
    history.append(grid)
    print(out)
print("period", period)
for row in grid:
    print("".join("#" if v else "." for v in row))
