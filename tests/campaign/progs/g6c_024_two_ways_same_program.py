def canon(n):
    pts = [(i - 2, i * i) for i in range(n)]
    total = 0
    for idx, (x, y) in enumerate(pts):
        if (x != 0 and not (y > 10)) or idx == 0:
            total += abs(x) + abs(y)
    half = total / 2
    grade = "hi" if total > 12 else ("mid" if total > 0 else "lo")
    return "OK%d:%d:%.2f:%d:%s:%.1f" % (int(half), total, half, len(pts), grade, 3.0)
for n in [0, 1, 3, 6, 9]:
    print(n, canon(n), "true", "true")
r = 7.0 / 3
print("%.2f %.2f %.1f" % (r, r, 1.0))
print(3, 7, 5, 0)
