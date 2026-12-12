from bisect import bisect_left
vals = [100, -7, 42, 100, 3, 42, 999, -7]
d = []
for v in sorted(vals):
    if v not in d:
        d.append(v)
ranks = [bisect_left(d, v) for v in vals]
print("distinct: " + " ".join(map(str, d)))
print("ranks: " + " ".join(map(str, ranks)))
print(f"max rank={max(ranks)}")
