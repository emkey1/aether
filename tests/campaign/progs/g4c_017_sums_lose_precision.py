def naive(xs):
    s = 0.0
    for x in xs:
        s = s + x
    return s

def kahan(xs):
    s = 0.0
    c = 0.0
    for x in xs:
        y = x - c
        t = s + y
        c = (t - s) - y
        s = t
    return s

r = repr
tenths = [0.1] * 10
cancel = [1e16, 1.0, -1e16, 1.0, 1e100, -1e100, 3.0]
harmonic = [1.0 / float(i) for i in range(1, 1001)]
backwards = harmonic[::-1]
acc = naive(tenths)
mean = sum([5, 3, 9, 3, 1]) * 1.0 / 5
# `sum` over a Real[] is the left-to-right sum (Python's own sum() compensates
# since 3.12, so it is not used here)
print(r(naive(tenths)), r(kahan(tenths)), r(acc), r(naive(tenths)), "true" if acc == 1.0 else "false")
print(r(naive(cancel)), r(kahan(cancel)), r(naive(cancel)))
print(r(0.0), r(0.0), r(0.0))
print(r(naive(harmonic)), r(naive(backwards)), r(kahan(harmonic)), r(naive(harmonic)))
print(r(mean), r(0.1 + 0.2 + 0.3), r(0.3 + 0.2 + 0.1), r(1e16 + 1.0 + 1.0), r(1.0 + 1.0 + 1e16))
