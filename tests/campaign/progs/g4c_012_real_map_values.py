inf = float("inf")
m = {}
for i in range(10):
    m["tenth"] = m.get("tenth", 0.0) + 0.1
m["neg0"] = -0.0
m["ninf"] = -inf
m["nan"] = inf - inf
m["big"] = 1e16
m["small"] = 1e-5
m["whole"] = float(123456789)
m["sub"] = 5e-324 * 3.0
m["tenth"] = m["tenth"] * 3.0
total = 0.0
for k in m:
    if k != "nan" and k != "ninf":
        total += m[k]
print("{" + ", ".join('"%s": %r' % (k, v) for k, v in m.items()) + "}")
print(len(m), repr(-0.0), repr(total), "true" if m["tenth"] == 3.0 else "false", "true")
