# Twin: rule 9 of the full guide says recursive tuple-returning functions and
# concurrent par-branch calls to the same tuple-returning function work.
def fp(n):
    x, y = 0, 1
    for _ in range(n):
        x, y = y, x + y
    return x, y
def work(n):
    acc = 0
    for _ in range(200):
        f, g = fp(n % 60)
        acc = (acc + f + g) % 1000003
    xs = [n, -n, n * 3, 7]
    return acc, max(xs) - min(xs) + fp(n % 10)[0]
s = 0
for i in range(64):
    a, b = work(i)
    s += a + b
r = [work(90), work(59), work(0)]
print(s, *[v for p in r for v in p])
