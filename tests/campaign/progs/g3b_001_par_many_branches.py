# Twin: 40 par branches, each with its own record, plus three array-parameter
# writers (full guide: an array parameter written and never returned is the
# caller's array); results gathered after the block joins.
def work(k):
    t = sum((i * k) % 97 for i in range(k * 500))
    return t, "w%d" % k, [i * k for i in range(k)]
res = [work(k) for k in range(40)]
tot = sum(r[0] for r in res)
labels = "".join(r[1] for r in res)
hs = sum(len(r[2]) * 1000 + sum(r[2]) for r in res)
print(tot)
print(labels)
print(hs, res[0][0], res[39][0], len(res[0][2]))
sq = [i * i for i in range(300)]
print(len(sq), sq[299], 1, 5, -6)
