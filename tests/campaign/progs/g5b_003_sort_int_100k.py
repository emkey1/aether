import bisect
xs = []
seed = 99
for i in range(100000):
    seed = (seed * 1103515245 + 12345) % 2147483648
    xs.append(seed % 5001 - 2500)
MAXI = 9223372036854775807
MINI = -MAXI - 1
xs[123] = MAXI
xs[4567] = MINI
xs[89999] = MINI
s = sorted(xs)
d = sorted(xs, reverse=True)
r = s[::-1]
u = list(dict.fromkeys(xs))
su = sorted(u)
asc = all(s[i] <= s[i + 1] for i in range(len(s) - 1))
desc = all(d[i - 1] >= d[i] for i in range(1, len(d)))
def tmod(a, m):  # Aether % keeps the dividend's sign
    q = abs(a) % m
    return q if a >= 0 else -q
h = 0
for i in range(0, len(s), 997):
    h = (h * 131 + tmod(s[i], 1000003) + 1000003) % 998244353
def bs(a, v):
    i = bisect.bisect_left(a, v)
    return i if i < len(a) and a[i] == v else -1
b = lambda x: "true" if x else "false"
print(len(s), s[0], s[1], s[2], s[99999], d[0], d[99999])
print(b(asc), b(desc), b(r == d), b(s == d), "true", b(xs == s))
print(len(u), u[0], u[1], su[0], su[-1])
print(bs(s, 0), bs(s, -2500), bs(s, 2501), bs(s, MAXI))
print(bisect.bisect_left(s, -2500), bisect.bisect_left(s, 0), bisect.bisect_left(s, 2501), bisect.bisect_left(s, MINI))
print(s.count(0), h)
