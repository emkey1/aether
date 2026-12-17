import math
lo = -9223372036854775808.0
under = 9223372036854774784.0
def rnd(x):  # half away from zero (manual: "round rounds half away from zero")
    return int(math.floor(abs(x) + 0.5)) * (1 if x >= 0 else -1)
print(math.floor(lo), rnd(lo), int(lo), math.ceil(under), int(-under))
print(math.floor(-9.2e18), rnd(-0.5), math.ceil(-0.5), rnd(2.5))
