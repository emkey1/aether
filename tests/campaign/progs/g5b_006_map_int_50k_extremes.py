m = {}
lo = -9223372036854775808
hi = 9223372036854775807
m[hi] = 1
m[lo] = 2
m[0] = 3
for i in range(49997):
    k = (i * 104729) % 99991 - 49995
    m[k * 92233720368547] = i
for i in range(1000):
    k = ((i * 104729) % 99991 - 49995) * 92233720368547
    m[k] += 1
m[hi] += 10
m.pop(lo, None)
m.pop(lo, None)
ks = list(m)
sk = sorted(ks)
memo = {0: 0, 1: 1}
for n in range(2, 90):
    memo[n] = memo[n - 1] + memo[n - 2]
total = 0
for k in m:
    total = (total + m[k]) % 1000000007
b = lambda x: "true" if x else "false"
print(len(m), ks[0], ks[1], ks[2], ks[-1])
print(sk[0], sk[-1], b(lo in m), b(hi in m), m[hi], m.get(lo, -7))
print(total, m[0], m.get(1, -1), memo[89], len(memo))
