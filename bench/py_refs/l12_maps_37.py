from bisect import bisect_left
xs = [2, 5, 5, 8, 13, 13, 13, 21, 34, 55]
for lo, hi in [(5, 13), (0, 100), (14, 21), (13, 14), (56, 60), (1, 5), (21, 22)]:
    n = bisect_left(xs, hi) - bisect_left(xs, lo)
    if n < 0:
        n = 0
    print(f"[{lo},{hi}): {n}")
