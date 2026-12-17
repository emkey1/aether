def row_sum(xs): return 0 if not xs else xs[0] + row_sum(xs[1:])
def total(rows):
    if not rows: return 0
    if len(rows) == 1: return row_sum(rows[0])
    mid = len(rows) // 2
    return total(rows[:mid]) + total(rows[mid:])
def widest(rows, best):
    return best if not rows else widest(rows[1:], max(best, len(rows[0])))
def flatten(rows): return [] if not rows else rows[0] + flatten(rows[1:])
def subsets(xs):
    if not xs: return [[]]
    tail = subsets(xs[1:])
    out = list(tail)
    for s in tail: out.append([xs[0]] + s)
    return out
grid = [[1, 2, 3], [], [4], [5, 6, 7, 8, 9], [], [-10]]
part = [list(r) for r in grid[2:4]]
part[0][0] = 400
part[1] = part[1][:2]
flat = flatten(grid)
subs = subsets([1, 2, 3])
print(total(grid), total([]), total(grid[:0]), total(grid[5:]), total(grid[6:]))
print(widest(grid, 0), widest([], -1), len(flat), row_sum(flat))
print(grid[2][0], len(grid[3]), part[0][0], len(part[1]), total(part))
print("".join("%d " % x for x in flat))
print(len(subs))
print("".join("[" + ",".join(str(v) for v in s) + "] " for s in subs))
