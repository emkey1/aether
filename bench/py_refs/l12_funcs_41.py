vs = [("a", 1.5), ("bb", 0.25), ("ccc", 12.0), ("dddd", 100.125)]
for l, v in vs: print(f"{l:>6}{repr(v):>9}")
t = 0.0
for _, v in vs: t += v
print(f"{'sum':>6}{repr(t):>9}")
print(f"{'half':>6}{repr(t / 2):>9}")
