ts = [("write spec", 2, 3.5), ("fix login", 1, 1.25), ("deploy", 3, 0.5), ("review", 2, 2.0), ("triage", 1, 4.0), ("docs", 3, 6.0)]
cost = lambda t, rate: t[2] * rate
for t in sorted(ts, key=lambda t: t[1]):
    print("P%d %s %.2fh cost=%.2f" % (t[1], t[0], t[2], cost(t, 40.0)))
lg = sorted(ts, key=lambda t: -t[2])[:3]
print("longest: " + ", ".join(t[0] for t in lg))
print("total cost=%.2f" % sum(cost(t, 40.0) for t in ts))
