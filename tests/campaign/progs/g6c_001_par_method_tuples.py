class Stats:
    def __init__(self):
        self.xs = []; self.lo = 0; self.hi = 0; self.total = 0; self.width = 0
    def bounds(self):
        if not self.xs:
            return (0, -1)
        return (min(self.xs), max(self.xs))
    def sum_count(self):
        return (sum(self.xs), len(self.xs))

def fill(s, seed, n):
    v = seed
    for _ in range(n):
        v = (v * 1103515245 + 12345) % 2147483648
        s.xs.append(v % 1000 - 500)
    s.lo, s.hi = s.bounds()
    t = s.sum_count()
    s.total = t[0] * 1000 + t[1]
    a, b = s.bounds()
    s.width = b - a

def show(tag, s):
    print("%s n=%d lo=%d hi=%d total=%d width=%d again=%d" % (tag, len(s.xs), s.lo, s.hi, s.total, s.width, s.sum_count()[0]))

a, b, c = Stats(), Stats(), Stats()
fill(a, 1, 5); fill(b, 7, 0); fill(c, 42, 300)
show("a", a); show("b", b); show("c", c)
rows = [Stats() for _ in range(5)]
for i in range(5):
    fill(rows[i], i * 13, i * 4)
for i in range(5):
    show("row%d" % i, rows[i])
print("empty par loop ran, 0")
