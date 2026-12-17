import math
t = lambda v: "true" if v else "false"
for r in [2.7, -2.7, 0.5, -0.5, 0.0, -0.0, 9007199254740993.0, 9.2e18, -9.2e18, 123456.999, -1e-300]:
    n = math.trunc(r)
    print(n, n, "true")
for n in [0, 1, -1, 2**63 - 1, -2**63, 9007199254740993]:
    print(float(n), float(n), "true", t(n != 0), t(n != 0), t(n != 0))
for b in [False, True]:
    print(int(b), int(b), float(b), float(b), "true")
