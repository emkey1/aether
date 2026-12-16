# Twin: a par loop passes captured scalars (Int, Text, Bool) and xs[i] of
# Int[][], Text[], Real[], Bool[] and record arrays; each worker's record is
# the caller's (spec: "whose records are the caller's").
import sys
sys.stdout.reconfigure(encoding="utf-8")
grid = [[], [1], [2, 3], [-4, 5, -6], [9223372036854774807], [0, 0, 0, 0]]
names = ["", "a", "héllo", "x y", "\U0001F600", "end"]
reals = [0.0, -0.5, 1e-9, 2.5, -1e15, 3.25]
flags = [True, False, False, True, True, False]
k, label, on = -7, "L", True
for i in range(6):
    n = sum(grid[i]) + len(grid[i]) * 1000
    b = flags[i] == on
    s = label + "-" + names[i] + "|" + format(reals[i] * 2.0, ".3f") + "|" + ("T" if b else "F") + "|" + str(i * k)
    print(n, s, format(reals[i] * reals[i], ".2f"))
