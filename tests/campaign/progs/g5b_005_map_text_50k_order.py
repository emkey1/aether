m = {}
for i in range(50000):
    m["k" + str(i * 7919 % 50000)] = i
for i in range(0, 50000, 5):
    m["k" + str(i)] = -i
for i in range(0, 50000, 3):
    m.pop("k" + str(i), None)
for i in range(0, 50000, 6):
    m["k" + str(i)] = i * 2
ks = list(m.keys())
vs = list(m.values())
h = 0
for k in ks:
    h = (h * 33 + int(k[1:]) + 1) % 1000000007
walked = 0
added = 0
for k in list(m.keys()):
    walked += 1
    if walked % 2 == 0:
        m["n" + k] = 1
        added += 1
    else:
        del m[k]
ks2 = list(m.keys())
b = lambda x: "true" if x else "false"
print(len(ks), len(vs), sum(vs), h)
print(ks[0], ks[1], ks[-1], vs[0], vs[-1])
print(b("k5" in m), b("k3" in m), b("k6" not in m), m.get("k5", 77), m.get("k3", 77))
print(walked, added, len(m), ks2[0], ks2[-1])
