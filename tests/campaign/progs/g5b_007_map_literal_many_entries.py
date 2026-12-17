def report(tag, m):
    ks = list(m)
    total = sum(m.values())
    b = lambda x: "true" if x else "false"
    if not ks:
        print(tag, len(m), total)
    else:
        print(tag, len(m), total, ks[0], ks[-1], b("w0" in m), b("w127" in m))
a = {"w%d" % i: i for i in range(127)}
bb = {"w%d" % i: i for i in range(128)}
c = {"w%d" % i: i * 2 for i in range(130)}
t = {"w%d" % i: i * 3 for i in range(300)}
ints = {i * 1000 - 70000: "v%d" % i for i in range(200)}
report("a", a)
report("b", bb)
report("c", c)
report("t", t)
print("i", len(ints), len(list(ints)), ints.get(-70000, "none"), ints.get(129000, "none"))
