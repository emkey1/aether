seats = [1, 2, 3, 4, 5, 6, 7]
def rot(xs, k):
    k %= len(xs)
    xs[:] = xs[k:] + xs[:k]
for k in [2, 9, 0, 5]:
    rot(seats, k)
    print(f"after rotate {k}:" + "".join(" " + str(x) for x in seats))
