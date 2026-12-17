rows = []
for i in range(4):
    xs = [(k * 37 + i * 3) % 11 - 5 for k in range(i * 3)]
    if not xs: xs = [0]
    rows.append(xs)
for i, xs in enumerate(rows):
    print("%d: %d %d %d" % (i, min(xs), max(xs), len(xs)))
for k, xs in (("first", rows[0]), ("last", rows[3])):
    print("%s: %d %d" % (k, min(xs), max(xs)))
print("best: %d %d" % (min(rows[2]), max(rows[2])))
