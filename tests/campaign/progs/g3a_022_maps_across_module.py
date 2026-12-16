words = "the cat and the hat and the bat sat on a mat".split(" ")
c = {}
for w in words:
    c[w] = c.get(w, 0) + 1
g = {}
for w in words:
    g.setdefault(len(w), []).append(w)
items = [w for w in words if c[w] > 1]
for k in c:
    print("%s=%d" % (k, c[k]))
for k in sorted(g):
    print("%d:%s" % (k, ",".join(g[k])))
print(len(items), "+".join(items))
print(0, -1, "false", "true")
print("{" + ", ".join('"%s": %d' % (k, v) for k, v in c.items()) + "}")
