xs = [10, -1, 7, 0, 99, -50]
n = len(xs)
shown = sum(len(xs[a:b]) for a in range(n + 1) for b in range(a, n + 1))
print(0, shown)

def show(v):
    return "[" + " ".join(str(x) for x in v) + "]"

print(show(xs[2:]), show(xs[2:]), show(xs[:3]), show(xs[:3]))
print(show(xs[n:]), show(xs[:0]), show(xs[3:3]), show(xs[1:][:2]), show(xs[1:5][1:3]))
grid = [[1, 2, 3], [4, 5, 6, 7], []]
items = [5, 6, 7, 8, 9]
print(show(grid[1][1:]), show(grid[1][1:4]), show([]), show(items[1:4]), show(items[1:4]))
s = "héllo, wörld"
cuts = [0, 0, 0, 3, 2, 9, 5, 100, 12, 12, 13, 20, 4, 2, 7, 1]
for k in range(len(cuts) // 2):
    a, b = cuts[2 * k], cuts[2 * k + 1]
    print(f"[{s[a:b]}] [{s[a:b]}] [{s[a:]}] [{s[:b]}]")
