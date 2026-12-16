xs = [1e300, -1e300, 1.7976931348623157e308, 1e-300, -1e-300, 5e-324, 1e22, -0.0001, 0.125, 0.375, -2.5, 123456789.123456789]
ps = [0, 1, 3, 17, 20, 40, -1, -100]
def ff(x, p=6):
    return "%.*f" % (max(p, 0), x)
def fmt(x, p=6):
    # format_float: a precision past 18 counts as 18 (full guide, 2026-12-16-2); x:0:p has no limit
    return ff(x, min(p, 18))
for x in xs:
    out = fmt(x)
    for p in ps:
        out += "|" + fmt(x, p)
    print(out)
    print(ff(x, 0) + "|" + ff(x, 2) + "|" + ff(x, 25) + "|" + str(len(ff(x, 2))))
print(fmt(0.1, 60))
print(ff(0.1, 60))
print(ff(-0.0, 3), ff(-1e-300, 0), ff(0.5, 0), ff(1.5, 0), ff(-0.5, 0))
