import sys
a = list(sys.argv[1:])
print("count", len(a))
for i, x in enumerate(a):
    print("%d [%s] %d %s" % (i, x, len(x), "true" if x.startswith("-") else "false"))
b = list(sys.argv[1:])
c = ["changed"] + a[1:] + ["extra"]
nth = lambda i: b[i] if i < len(b) else "?"
print(len(c), len(b), b[0], nth(0), nth(len(b) - 1), nth(99))
print("true")
