def b(v):
    return "true" if v else "false"

out = ""
for xs in [[], [5], [1, 9, 3], [0, 10], [2, 4, 6, 8], [-1, 5]]:
    a = all(0 < x < 10 for x in xs)
    n = 5 in xs
    out += b(a) * 2 + b(n) * 2 + " "
print(out)
print("true", "false", "true", "false")
print("true", "true")
out = ""
for w in ["", "abc", "a1c", "ZZ", "   "]:
    a = all(c.isascii() and c.isalpha() for c in w)
    h = "1" in w
    out += b(a) * 2 + b(h) * 2 + " "
print(out)
out = ""
r = [0, 10, 3, 10, 0, -3, 5, 5, 1, -6, 6, 4, 6, -6, -5]
for k in range(len(r) // 3):
    a, bb, s = r[3 * k:3 * k + 3]
    vals = list(range(a, bb, s))
    out += b(all(i % 3 == 0 for i in vals)) * 2 + b(any(i < 0 for i in vals)) * 2 + " "
print(out)
vals = [3, 7, -1, 12]
print(b(all(v > -5 for v in vals)) * 2 + b(any(v > 10 for v in vals)) * 2, "true3", "false1")  # all stops at the first false (x = 1)
