def tdiv(a, b):
    q = abs(a) // abs(b)
    return q if (a >= 0) == (b > 0) else -q
def tmod(a, b):
    return a - b * tdiv(a, b)
def B(v):
    return "true" if v else "false"
a, b = 6, 3
p = [
    1 + 2 * 3 - tmod(tdiv(4, 2), 3),
    1 << (2 + 1),
    (6 & 3) | (8 ^ 5),
    5 ^ (3 & 6),
    1 | (2 ^ 3),
    12 ^ (10 & 7),
    -8 >> (1 + 1),
    (100 - 2) << 1,
    5 ^ -1,
    -3 * -2,
    tmod(2 * 3, 4),
    tdiv(20, 3) * 3,
    7 - 3 - 2,
    tdiv(tdiv(100, 10), 3),
    (2 << 1) << 2,
    (64 >> 2) >> 1,
    tmod(17, 5) * 2,
    -1 ^ 1,
    a & (b << 1),
    a | ((b & 1) ^ 2),
]
print(" ".join(str(v) for v in p[:10]))
print(" ".join(str(v) for v in p[10:]))
q = [
    True or (False and False),
    (not True) or True,
    (not False) and False,
    True != True,
    True != False,
    (True and False) or True,
    (1 + 2 == 3) and (4 > 3),
    ((a & b) != 0) or ((a < b) and (b < 0)),
    (a > b) == True,
    (not (a == b)) and (not (a < b)),
    (a < b) | (b < a),
]
print(" ".join(B(v) for v in q))
# eager: & | ^ evaluate both sides (6 calls); short-circuit: && || and or (4 calls)
print(B(False) + B(True) + B(True), 6, B(False) + B(True) + B(False) + B(True), 4)
ns = [7, -7, 7, -7, 0, 0, 1, -1, 2**63 - 1, -(2**63 - 1), -2**63, 5, -5, 13, -13]
ds = [2, 2, -2, -2, 5, -5, -1, 1, -1, 2, 2, 7, 7, -4, -4]
print("".join("%d/%d/%d " % (tdiv(n, d), tmod(n, d), tmod(n, d)) for n, d in zip(ns, ds)))
wrapped = "".join(str((tmod(i, 5) + 5) % 5) for i in range(-7, 8, 3))
odd = sum(1 for i in range(-5, 6) if tmod(i, 2) != 0)
print(wrapped, odd, tdiv(-7, 2), tmod(-7, 2), 3.5, -3.5)
