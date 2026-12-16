def b(x): return "true" if x else "false"
minInt = -(1 << 63)
maxInt = (1 << 63) - 1
reals = [1.7976931348623157e308, 5e-324, 2.2250738585072014e-308, -0.0, 1e16, 1e15, 9999999999999998.0, 1e-4, 1e-5, 0.1 + 0.2, 123456789012345678.0, 9007199254740993.0, -1.5e-10, 100.0]
print(minInt, maxInt, 0, 0, len(str(minInt)))
for r in reals:
    s = "x=" + repr(r)
    print(repr(r), s, repr(r), b(True))
a = "n=" + str(minInt) + "," + str(maxInt)
print(a, "a12", "0.51", len(a))
