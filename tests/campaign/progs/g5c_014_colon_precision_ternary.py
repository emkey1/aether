for r in [3.14159, -2.71828, -0.0, 0.0001, 123456789.987654, 1e20, -0.996, 7.0]:
    a = "%.2f" % r
    print(a, a, a, "%.0f" % r, "%.0f" % r, "%.4f" % r, sep="|")
print(5, 5, "5.00")
label = ""
for k in [-7, 0, 9]:
    label += ("even" if k % 2 == 0 else "odd") + ","
    s = 1 if k > 0 else (-1 if k < 0 else 0)
    print(k, s, s, 1.5 if k > 0 else -0.5, abs(k))
print(label)
