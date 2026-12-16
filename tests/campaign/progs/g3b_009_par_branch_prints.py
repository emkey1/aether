# Twin: par branches print whole lines in no fixed order (manual: "their lines
# interleave in no fixed order"); a par block may sit inside an fx block, since
# an fx block holds any statements. Compared as a multiset of lines.
print("start")
for k in (1, 2, 3):
    for j in range(4):
        print("branch %d line %d %d" % (k, j, k * 1000 + j))
print("joined 6")
for i in range(8):
    print("t%d sq %d" % (i, i * i))
