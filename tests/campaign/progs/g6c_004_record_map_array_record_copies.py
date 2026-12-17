class Item:
    def __init__(self, name, qty): self.name, self.qty = name, qty
    def __eq__(self, o): return self.name == o.name and self.qty == o.qty

class Store:
    def __init__(self, title): self.title = title; self.bins = {}; self.counts = {}
    def __eq__(self, o): return self.title == o.title and self.bins == o.bins and self.counts == o.counts

def restock(s, k, n):
    if k not in s.counts: s.counts[k] = []
    s.counts[k] = s.counts[k] + [n]

def qty_of(s, k):
    if k not in s.bins: return -1
    return sum(it.qty for it in s.bins[k])

b = lambda v: "true" if v else "false"
s1 = Store("main")
s1.bins["x"] = [Item("bolt", 3), Item("nut", 5)]
s1.bins["y"] = []
s1.counts["x"] = [1, 2, 3]
s2 = s1
s2.title = "alias"
m = {k: list(v) for k, v in s1.counts.items()}
m["x"][0] = 99
m["z"] = [7]
bins = {k: list(v) for k, v in s1.bins.items()}   # arrays copied, records shared
bins["x"][1].qty = 50
bins["x"] = bins["x"] + [Item("gear", 1)]
restock(s2, "x", 4)
restock(s1, "w", 0)
print(s1.title, b(s1 is s2), b(s1 == s2))
print(len(s1.counts["x"]), s1.counts["x"][0], s1.counts["x"][3], b("z" in s1.counts), len(s1.counts))
print(m["x"][0], len(m["x"]), len(m))
print(qty_of(s1, "x"), qty_of(s1, "y"), qty_of(s1, "q"), len(s1.bins["x"]), len(bins["x"]))
s3 = Store("alias")
s3.counts["w"] = [0]
s3.counts["x"] = [1, 2, 3, 4]
s3.bins["y"] = []
s3.bins["x"] = [Item("bolt", 3), Item("nut", 50)]
print(b(s1.counts == s3.counts), b(s1.bins == s3.bins), b(s1 == s3), b(s1 is s3))
s3.bins["x"][0].qty = 4
eq_after = s1 == s3
s3.bins["x"][0].qty = 3
eq_back = s1 == s3
del s3.counts["w"]
eq_removed = s1 == s3
print(b(eq_after), b(eq_back), b(eq_removed), len(s3.counts))
