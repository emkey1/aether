from decimal import Decimal, ROUND_HALF_UP
xs = [2.675, 1.005, 0.125, -0.125, 1.45, -1.45, 8.345, 0.285, 1.0049999, 2.5, -2.5, 0.5, -0.5, 1e20, 7000000000000.0, 1.0, 123.456, 0.0, 99.995, -99.995, 1234.5678, 0.045, 1.555, 2.345, 1e-7, 4503599627370495.5]
ds = [2, 2, 2, 2, 1, 1, 2, 2, 2, 0, 0, 0, 0, 2, 2, 15, 1, 3, 2, 2, 3, 2, 2, 2, 3, 0]
for x, d in zip(xs, ds):
    # the guide's reading: the written (shortest) decimal, half away from zero
    r = float(Decimal(repr(x)).quantize(Decimal(1).scaleb(-d), rounding=ROUND_HALF_UP))
    print(repr(x), d, repr(r), "%.*f" % (d, r))
