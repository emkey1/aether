def quo(a, b):
    q = abs(a) // abs(b)
    return -q if (a < 0) != (b < 0) else q

def rem(a, b):
    return a - b * quo(a, b)

lo = -(1 << 63)
hi = (1 << 63) - 1
for d in [-1, 1, lo, hi, 2, -2, 3, -3]:
    print(rem(lo, d), rem(hi, d), quo(hi, d))
print(quo(lo, hi), quo(lo, lo), quo(lo, 1), quo(lo, 2), quo(lo, -2))
print(rem(lo, -1), rem(lo, -1), rem(lo, -1))
