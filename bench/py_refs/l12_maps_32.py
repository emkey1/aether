a, b, c = 6, 15, 4
def spread(xs): return max(xs) - min(xs)
def head(xs): return xs[0]
t = lambda x: "true" if x else "false"
print(f"sum={sum([a, b, c])}")
print(f"spread={spread([a, b, c, a * c])}")
print(f"head={head([b, a])}")
print(f"same={t([a, c] == [6, 4])}")
print(f"has15={t(15 in [a, b, c])}")
