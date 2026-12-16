def r(v): return repr(float(v))
tot = 0.0
for w in [1, 2, 3, 6, 10]:
    cost = 5.0 if w <= 2 else w * 1.75
    tot += cost
    print(f"parcel {w} kg: cost={r(cost)}")
print(f"sum={r(tot)}")
charged = 30.0 if tot > 30.0 else tot
print(f"charged={r(charged)}")
