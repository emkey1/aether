a = [7] * 100000
calls = 1  # [next(); 1000] evaluates next() once -> 10
b = [10] * 1000
calls = 2  # [3; next()] -> n = 20
c = [3] * 20
ts = ["ab"] * 50000
joined = "".join(ts)
rs_sum = 0.25 * 100000
grid = [[0] * 300 for _ in range(300)]
for i in range(300):
    grid[i][i] += i
grid[0][299] = 5
g2 = [[1, 2, 3] for _ in range(50000)]
g2[0][0] = 9
row = [1, 8, 3]
gsum = sum(sum(r) for r in grid)
a[0] = 0
a[99999] = -1
print(len(a), sum(a), a[1], a[99998])
print(0, 0, calls, sum(b), len(c), sum(c))
print(len(ts), len(joined), joined[99998:], repr(rs_sum))
print(gsum, grid[1][299], grid[299][0], len(grid[150]))
print(g2[0][0], g2[1][0], g2[49999][1], row[0], row[1], len(g2))
