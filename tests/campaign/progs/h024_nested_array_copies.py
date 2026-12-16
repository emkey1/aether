import copy as cp
def b(x): return "true" if x else "false"
def show(tag, g):
    print(tag + ":" + "".join(" [" + ",".join(str(v) for v in r) + "]" for r in g))
grid = [[0] * 3 for _ in range(2)]
grid[0][1] = 5
copy = cp.deepcopy(grid)
copy[1][2] = 9
copy[0] = copy[0] + [7]
jag = [[1], [], [2, 3, 4]]
jag[1] = jag[1] + [8, 8]
jag[2][0] = jag[0][0] + jag[2][2]
lit = [list(grid[0]), list(copy[1])]
lit[0][0] = -1
row = list(grid[1])
row[0] = 42
deep = [[[1, 2], [3]], [[4]]]
d2 = cp.deepcopy(deep)
d2[0][1][0] = 30
d2[1] = d2[1] + [[5, 6]]
show("grid", grid); show("copy", copy); show("jag", jag); show("lit", lit)
show("deep0", deep[0]); show("d2_0", d2[0]); show("d2_1", d2[1])
print(row[0], len(deep[1]), len(d2[1]), b(grid == copy), b(jag[1] == [8, 8]))
