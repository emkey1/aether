def b(x): return "true" if x else "false"
xs = [3, 8, 1]; ys = [8, 9]
print(b(True), b(False), 12, 4)
print(b(all(xs[i] <= xs[i + 1] for i in range(len(xs) - 1))), b(any(i == 9 for i in range(0, 10, 3))), b(True))
print(b(all(any(y >= x for y in ys) for x in xs)), b(any(all(y > x for y in ys) for x in xs)), b(True))
print(b(True), b(True), b(True), b(True))
print(b(True), b(True))
