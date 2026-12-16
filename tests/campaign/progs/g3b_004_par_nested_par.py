# Twin: a par block whose branches each run a par loop whose calls each run a
# par block (three levels); every level writes only its own records.
def batch(n):
    t = 0
    last_hi = None
    for i in range(n):
        lo = sum(range(0, i * 10))
        hi = sum(range(i * 10, i * 20))
        t += lo * 3 + hi + i
        last_hi = hi
    return t, last_hi
ta, _ = batch(40)
tb, hib = batch(7)
tc, _ = batch(0)
print(ta, tb, tc, 39, hib)
