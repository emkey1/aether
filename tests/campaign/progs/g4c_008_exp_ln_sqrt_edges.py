import math
inf = float("inf")
nan = inf - inf

def exp(x):
    try:
        return math.exp(x)
    except OverflowError:   # IEEE overflow is inf (as `1e308 * 10.0` is)
        return inf

r = repr
print(*[r(v) for v in [exp(0.0), exp(-0.0), exp(1.0), exp(-745.0), exp(-746.0), exp(709.0), exp(710.0)]])
print(*[r(v) for v in [exp(inf), exp(-inf), exp(nan), exp(1), exp(-1e-300), exp(1e-300)]])
print(*[r(v) for v in [math.log(1.0), math.log(5e-324), math.log(1.7976931348623157e308), math.log(inf), math.log(nan), math.log(2), math.log(2.2250738585072014e-308)]])
print(*[r(v) for v in [math.log10(1e-300), math.log10(1e300), math.log10(5e-324), math.log10(inf), math.log10(1000), math.log10(2.0), math.log10(1e22)]])
print(*[r(v) for v in [math.sqrt(-0.0), math.sqrt(0.0), math.sqrt(5e-324), math.sqrt(inf), math.sqrt(nan), math.sqrt(2), math.sqrt(1.7976931348623157e308), math.sqrt(1e-310)]])
