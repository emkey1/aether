inf = float("inf")
nan = inf - inf
xs = [inf, -inf, nan, -0.0, 0.0, -2.5, -0.4, 1e20, 5e-324, 123.456, -999.95]
for x in xs:
    print("[%12.3f][%1.0f][%s][%.0f][%40.1f][%s]" % (x, x, repr(x).rjust(12), x, x, repr(x).rjust(3)))
