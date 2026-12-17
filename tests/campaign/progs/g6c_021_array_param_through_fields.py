items = []
log = []
def push(xs, v): xs.append(v)
def push_twice(xs, v): push(xs, v); push(xs, v + 1)
def stamp(xs, tag): xs.append(tag + str(len(items)))
push_twice(items, 5); push(items, -1)
stamp(log, "a")
items.sort()
stamp(log, "b")
d = [x * 2 for x in items]
grid = [[1, 2, 3], [4, 5, 6], [7]]
for i in range(2): grid[1][i] += 100 * (i + 1)
grid[0][0], grid[0][2] = grid[0][2], grid[0][0]
built = []
for i in range(3): push_twice(built, i * 10)
print("".join("%d " % x for x in items) + "| " + ",".join(log) + " | %d %d %d" % (d[0], d[2], items[2]))
print("".join("".join("%d " % x for x in row) + "/ " for row in grid))
print("".join("%d " % x for x in built) + "| 0")
