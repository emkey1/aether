def piece(i):
    d = str(i % 10)
    return d + "-" + chr(97 + i % 26) + d * 7
parts = [piece(i) for i in range(100000)]
t = "".join(parts)
u = t
pre = "".join(piece(i) for i in range(20000))
j = t
jcomma = ",".join(parts)
b = lambda x: "true" if x else "false"
print(len(t), len(u), len(j), len(jcomma), len(pre))
print(b(t == j), b(u == t), b(pre == j[:200000]), t[:20], t[999990:])
print(t.count("9-"), t.find("5-z"), jcomma.count(","), jcomma[1099980:])
