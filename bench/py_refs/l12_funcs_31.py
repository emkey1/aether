items = [("washer", 0.05, 300), ("bolt", 0.25, 40), ("nut", 0.1, 120)]
def lineCost(it): return it[1] * it[2]
def dearest(xs):
    best = xs[0]
    for it in xs[1:]:
        if lineCost(it) > lineCost(best): best = it
    return best[0]
for it in sorted(items, key=lambda t: t[0]):
    print(f"{it[0]}: {it[2]} x {repr(it[1])} = {lineCost(it):.2f}")
total = 0.0
for it in items: total += lineCost(it)
print(f"total={total:.2f}")
print(f"box of 12 bolts={repr(0.25 * 12)}")
print(f"dearest={dearest(items)}")
