def manual(a, b, k):
    if k == 0:
        return "<>"
    out = ""
    i = a
    if k > 0:
        while i < b:
            out += f"{i} "
            i += k
    else:
        while i > b:
            out += f"{i} "
            i += k
    return "<" + out + ">"

cases = [0, 10, 3, 0, 9, 3, 10, 0, -3, 5, 5, 1, 5, 5, -1, 0, 1, 100,
         -5, 5, 4, 3, 0, 1, 0, 3, -1, 7, 0, 0, -1, -10, -4, 100, 99, -1]
for c in range(len(cases) // 3):
    a, b, k = cases[3 * c:3 * c + 3]
    print(f"{a} {b} {k}: {manual(a, b, k)} {manual(a, b, k)}")
lit = "".join(f"{i} " for i in range(20, -1, -7))
print(lit + "| " + manual(20, -1, -7))
skip = "".join(f"{i} " for i in range(0, 20, 3) if i % 2 != 0)
print(skip + "| " + skip)
print(3, 36, 1)
bump = ""
i = 0
while i < 20:
    bump += f"{i} "
    i += 1
    i += 3
print(bump)
