t = lambda v: "true" if v else "false"
m = {"ab": 1, "": 0, "é": 2}
for p in ["ab", "a", "", "é", "e", "AB"]:
    w1 = p in m
    w2 = p not in m
    print("[" + p + "]", t(w1), t(w1), t(w2), t(w2), "true")
im = {0: "zero", -3: "neg", 2**63 - 1: "max"}
for k in [0, -3, 3, 2**63 - 1, -2**63]:
    alt = (k in im) or (k + 3 in im)
    print(k, t(k in im), t(k not in im), t(k in im), t(alt))
print("true", 1)
print("true false true false")
print("true true true false")
print("true true true")
grid = [[1, 2], [0, 3], [5]]
holes = [[1], []]
print(t(all(any(v > 0 for v in r) for r in grid)), t(all(any(v > 0 for v in r) for r in holes)), t(any(all(v > 100 for v in r) for r in holes)))
