# Twin: @pure functions (recursive with contracts, mutually recursive, a pure
# method, a pure nested fn reading an enclosing local, and the pure has_*
# probes and aether_version) called from par branches and a par loop.
import math
def work(k):
    base = k * 2
    n = base * k + math.factorial(max(k % 6, 1)) + (k * 3 + (-k) * 1)
    t = "even" if k % 2 == 0 else "odd"
    return n, t, True
res = [work(i) for i in range(25)]
s = sum(r[0] for r in res)
evens = sum(1 for r in res if r[1] == "even")
oks = sum(1 for r in res if r[2])
a = work(100)
b = work(7)
print(s, evens, oks, a[0], a[1], b[0], b[1], "true")
