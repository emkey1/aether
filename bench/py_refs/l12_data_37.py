class P:
    def __init__(s, name, price, stock):
        s.name, s.price, s.stock = name, price, stock
    def value(s): return s.price * s.stock
    def restock(s, n): s.stock += n
ps = [P("lamp", 19.5, 4), P("desk", 120.0, 2), P("pen", 1.25, 40), P("chair", 45.0, 4), P("mug", 6.75, 4)]
ps[0].restock(6)
ps[1].restock(1)
for p in sorted(ps, key=lambda p: p.stock):
    print("%s stock=%d value=%.2f" % (p.name, p.stock, p.value()))
print(" > ".join(p.name for p in sorted(ps, key=lambda p: p.price, reverse=True)))
