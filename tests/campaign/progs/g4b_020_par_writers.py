a = ["a%d" % (i * i) for i in range(40)]
b = ["β%d" % (i * i) for i in range(7)]
print("a %d %s %s b %d %s" % (len(a), a[0], a[39], len(b), ",".join(b)))
for i in range(6):
    ok = i != 3
    print("part %d wrote %s read %s width %d" % (i, "true" if ok else "false", "true" if ok else "false", i if ok else 0))
