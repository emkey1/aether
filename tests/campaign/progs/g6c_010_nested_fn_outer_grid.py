import sys
sys.setrecursionlimit(10000)
def islands(grid):
    seen = [[False] * len(row) for row in grid]
    sizes = []
    def fill(r, c):
        if r < 0 or r >= len(grid): return 0
        if c < 0 or c >= len(grid[r]): return 0
        if seen[r][c] or grid[r][c] != "#": return 0
        seen[r][c] = True
        return 1 + fill(r + 1, c) + fill(r - 1, c) + fill(r, c + 1) + fill(r, c - 1)
    for r in range(len(grid)):
        if not grid[r]: continue
        for c in range(len(grid[r])):
            n = fill(r, c)
            if n > 0: sizes.append(n)
    return sizes
def windowed(xs, w):
    weights = [1] * w
    log = []
    for i in range(len(xs) - w + 1):
        if i == 1: weights = [w] * w
        d = sum(weights[k] * xs[i + k] for k in range(len(weights)))
        if d < 0: log.append("neg@%d" % i); continue
        log.append(str(d))
        if d > 100: log.append("big"); break
    return " ".join(log)
def depth_sum(xs, depth):
    acc = sum(x * depth for x in xs)
    if depth < 3 and len(xs) > 1: acc += depth_sum(xs[1:], depth + 1)
    return acc
grid = ["##..#", "#...", "", "..###", "#", ".#.#.#"]
sizes = islands(grid)
print("".join("%d " % s for s in sizes) + "| %d %d %d" % (len(sizes), sum(sizes), 0))
print(windowed([3, -9, 4, 1, 60, 5, 2], 2))
print(windowed([1, 2], 3) + "|")
print(depth_sum([1, 2, 3, 4], 1))
