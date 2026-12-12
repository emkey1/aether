a = {0: 1.5, 3: -2.0, 5: -1.0, 7: 4.0, 12: 0.5}
b = {3: 3.0, 5: 1.0, 7: 2.5, 12: -4.0, 20: 6.0}
def dot(a, b):
    s = 0.0
    for i in a:
        if i in b:
            s += a[i] * b[i]
    return s
def addVec(a, b):
    r = {}
    for i in a:
        r[i] = a[i] + b.get(i, 0.0)
    for i in b:
        if i not in a:
            r[i] = b[i]
    return {k: v for k, v in r.items() if v != 0.0}
print(f"dot={dot(a, b):.2f}")
s = addVec(a, b)
print(f"nonzero={len(s)}")
for k in sorted(s):
    print(f"{k}: {s[k]:.2f}")
