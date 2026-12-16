items = [("Crème brûlée", 2, 6.5), ("Tea", 3, 2.25), ("Espresso doppio grande", 1, 4.8), ("Açaí bowl", 1, 9.95)]
print(f"{'item':>14}{'qty':>5}{'amount':>10}")
tot = 0.0
for n, q, p in items:
    a = q * p; tot += a
    print(f"{n:>14}{q:>5}{a:>10.2f}")
print(f"{'TOTAL':>14}     {tot:>10.2f}")
