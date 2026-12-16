stock = [("pear", 3, 0.5), ("apple", 10, 0.25), ("fig", 0, 2.0), ("kiwi", 4, 0.5), ("date", 7, 1.75)]
for n, q, p in stock:
    print(n, q, "%.2f" % (q * p))
print("".join(n + "," for n, q, p in sorted(stock, key=lambda t: t[2])))
print("".join(n + "," for n, q, p in sorted(stock, key=lambda t: t[0], reverse=True)))
more = [(n, q + 2, p) for n, q, p in stock]
print(stock[0][1], more[0][1], 0, 0)
def cheapest(xs):
    best = xs[0]
    for t in xs:
        if t[2] < best[2]:
            best = t
    return best
print(cheapest(stock)[0], repr(cheapest(more)[2]))
print("%.3f" % sum(q * p for n, q, p in more))
