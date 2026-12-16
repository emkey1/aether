import math

def rnd(x):
    # half away from zero; x - trunc(x) is exact for a double
    t = math.trunc(x)
    f = x - t
    if f >= 0.5:
        t += 1
    elif f <= -0.5:
        t -= 1
    return t

xs = [-9223372036854775808.0, 9223372036854774784.0, -9223372036854774784.0, 0.5, -0.5, 1.5, -1.5, 2.5, -2.5,
      0.49999999999999994, -0.49999999999999994, -0.0, 1e-300, -1e-300, 2251799813685248.5, -2251799813685248.5,
      2.9999999999999996, -2.9999999999999996, 1e18, -1e18]
for x in xs:
    print(repr(x), math.trunc(x), math.trunc(x), math.floor(x), math.ceil(x), rnd(x))
