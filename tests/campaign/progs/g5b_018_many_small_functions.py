N = 400
def op(i, x):
    c = (i * 37) % 101
    o = i % 4
    if o == 0: return x + c
    if o == 1:
        v = x * 3
        q = abs(v) % 1000003
        return q if v >= 0 else -q
    if o == 2: return x - c
    return x ^ c
def f(i, x):
    for j in range(i, N):
        x = op(j, x)
    return x
acc = 0
for r in range(2000):
    acc = (acc + f(0, r)) % 1000000007
def pick(k):
    return f(k * 2, k) if 0 <= k < 200 else -1
def tmod(a, m):
    q = abs(a) % m
    return q if a >= 0 else -q
p = 0
for k in range(201):
    p = tmod(p * 31 + pick(k), 1000000007)
print(acc, f(0, 0), f(399, 5), p)
