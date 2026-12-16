def rem(a, b):
    r = abs(a) % abs(b)
    return -r if a < 0 else r
lo = -(1 << 63)
print(rem(lo, -1), rem(lo, -1), rem(lo, 1), rem(lo, lo), rem(-7, lo))
print(rem(lo, 3), rem(lo, -3), rem((1 << 63) - 1, -2))
