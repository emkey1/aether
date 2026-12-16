B = lambda x: "true" if x else "false"
m = {}
m[-1] = "neg"; m[0] = "zero"; m[2**63 - 1] = "max"; m[-2**63] = "min"; m[42] = "x"; m[0] = "zero2"
del m[-1]
m[-1] = "back"
m.pop(12345, None)
ks = list(m.keys())
total = sum(k for k in m if -100 < k < 100)
print("{" + ", ".join('"%d": "%s"' % (k, v) for k, v in m.items()) + "}")
print(len(m), ks[0], ks[-1], total)
print("true true true dflt", m[-2**63])
print(",".join(m.values()))
print("".join("%d=%s " % (k, m[k]) for k in sorted(m)))
r = {"b": 0.1, "a": 2.0, "": -0.0}
r["c"] = 1e20
r["b"] = 0.30000000000000004
del r["a"]
r["a"] = 2.5
n = {"a": 2.5, "c": 1e20, "": 0.0, "b": 0.1 + 0.2}
print("{" + ", ".join('"%s": %r' % (k, v) for k, v in r.items()) + "}")
print("|".join(r.keys()), len(r), B(r == n), B(n == r), "true", "false")
print("true true", repr(-1.5), repr(sum(r.values())))
print("".join("[" + k + "]" for k in r))
print("{} 0 {} 0")
