rs = [1.5, -0.25, 1e-3]
m = sum(rs) / len(rs)
s = 0.0
for x in rs:
    s += x
m = s / len(rs)
grid = [[0.1, 0.2], [], [3.0]]
total = 0.0
for row in grid:
    rsum = 0.0
    for x in row:
        rsum += x
    total += rsum
print(m, "true", 0.0, total)
print(2.5 + 4.75, -1.0)
print("pen", 0.5, 3, "none", 0)
print("rate", 0.125, "x", -2.0, m * 2.0, 7.0 / 2.0, "mut")
loud = [w.upper() + "!" for w in ["ab", "", "çé"]]
loud = ["AB!", "!", "çé!"]
print(",".join(loud), len(loud[2]))
