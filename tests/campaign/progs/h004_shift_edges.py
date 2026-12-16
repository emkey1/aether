M = (1 << 64) - 1
def wrap(v):
    v &= M
    return v - (1 << 64) if v >= 1 << 63 else v
def shl(a, b):
    return 0 if b >= 64 else wrap(a << b)
def shr(a, b):
    return a >> min(b, 64)
print(shl(1, 63), shl(1, 64), shl(1, 65), shl(3, 62), shl(-1, 63))
print(shr(-16, 2), shr(-1, 63), shr(-1, 64), shr((1 << 63) - 1, 64))
for s in [0, 1, 31, 32, 33, 62, 63, 64, 65, 100, 127, 128]:
    print("%d: %d %d %d %d %d" % (s, shl(1, s), shl(-1, s), shr(-1, s), shr(shl(1, 62), s), shl(255, s)))
