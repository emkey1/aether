def cond(n):
    i = 0
    acc = 0
    while i < n:
        acc = acc * 3 + i
        i += 1
    return acc

def rng(a, b):
    return "[" + "".join(str(i) + "," for i in range(a, b)) + "]"

def skip(xs):
    acc = 0
    for x in xs:
        if x % 3 == 0:
            continue
        if x > 20:
            break
        acc += x
    return acc

print("".join(f"{cond(n)}/{cond(n)} " for n in [0, 1, 2, 5, -1]))
pairs = [3, 3, 5, 2, -3, 2, 0, 1, -1, 0]
for k in range(len(pairs) // 2):
    a, b = pairs[2 * k], pairs[2 * k + 1]
    print(rng(a, b), rng(a, b))
xs = [1, 2, 3, 4, 5, 6, 7, 30, 8]
print(skip(xs), skip(xs), skip([]), skip([]))
down = "".join(f"{i} " for i in range(10, 0, -3))
word = "hé!"
rev = word[::-1]
keys = "zam"
n = 0
while True:
    n += 7
    if n > 50:
        break
g = 0
for r in range(4):
    for c in range(r):
        g += r * 10 + c
print(down + "| " + down)
print(rev, rev, keys, keys)
print(n, n, g, g)
