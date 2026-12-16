ints = [0, -7, 42, -(1 << 63), (1 << 63) - 1]
reals = [0.0, -0.0, -3.14159, 1e20, 1e-7, 2.5, -1234.5678]
texts = ["", "a", "\U0001F600", "é", "日本", "abcdefgh"]
def iw(n, k): return str(n).rjust(k)
def rw(r, k): return repr(r).rjust(k)
def rp(r, k, p): return ("%.*f" % (p, r)).rjust(k)
for n in ints:
    print("[" + "][".join([iw(n, 1), iw(n, 4), iw(n, 6), iw(n, 0), iw(n, 8), iw(n, 18)]) + "]")
for r in reals:
    print("[" + "][".join([rw(r, 1), rw(r, 9), rp(r, 0, 0), rp(r, 9, 2), rp(r, 2, 3), rp(r, 6, 2), rp(r, 0, 3)]) + "]")
for t in texts:
    print("[" + "][".join([t.rjust(0), t.rjust(1), t.rjust(3), t.rjust(6)]) + "]")
print("[" + "][".join(["true".rjust(6), "false".rjust(1), "false", "true"]) + "]")
print("|".join([iw(-5, 4), rp(0.5, 4, 0), rp(1.5, 4, 0), rp(-0.4, 3, 0)]) + "|")
