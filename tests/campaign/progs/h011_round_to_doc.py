from decimal import Decimal, ROUND_HALF_UP
def rt(x, d):
    v = float(Decimal(repr(x)).quantize(Decimal(1).scaleb(-d), rounding=ROUND_HALF_UP))
    return repr(v + 0.0)  # -0.0 stays -0.0 only if that is what Aether prints; see triage
print(rt(2.675, 2), rt(-2.5, 0), rt(2.5, 0), rt(0.125, 2))
print(rt(1.005, 2), rt(-1.005, 2), rt(0.5, 0), rt(1.45, 1))
print(rt(3.14159, 3), rt(100.0, 2), rt(0.0, 3), rt(-0.004, 2))
print(rt(123.456, 1), rt(9.995, 2), rt(2.0, 5), rt(1e10 + 0.5, 0))
