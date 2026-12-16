import math
from decimal import Decimal, ROUND_HALF_UP
def r2(x):
    v = math.floor(abs(x) * 100 + 0.5) / 100
    return math.copysign(v, x)
def r2d(x):
    return float(Decimal(repr(x)).quantize(Decimal("0.01"), rounding=ROUND_HALF_UP))
ds = [("defense", 7000000000000.0), ("research", 1234567890.125), ("parks", 98765.4321), ("audit", 0.005), ("festival", 450000000000.5)]
tot = 0.0
for n, a in ds:
    v = r2(a)
    assert v == r2d(a), (n, v, r2d(a))
    tot += v
    print(f"{n}: {repr(v)}")
assert r2(tot) == r2d(tot), (tot, r2(tot), r2d(tot))
print(f"total: {repr(r2(tot))}")
