n = 1000
g = [[(r * 1009 + c * 7919) % 10007 for c in range(n)] for r in range(n)]
total = sum(sum(row) for row in g)
diag = sum(g[r][r] for r in range(n))
g[3] = g[3] + [1, 2, 3]
g[4] = g[4][:10]
g[5] = []
g.append([7, 7])
widths = sum(len(r) for r in g)
print(total, diag, "false", "true", g[0][0], g[0][0])
print(len(g), widths, g[3][1002], len(g[4]), len(g[5]), g[1000][1])
