subsets = [[]]
for x in [1, 2, 3, 4]:
    cur = list(subsets)
    for s in cur:
        subsets = subsets + [s + [x]]
for s in subsets:
    print("{" + ",".join(map(str, s)) + "}")
print(f"count={len(subsets)}")
print(f"total size={sum(len(s) for s in subsets)}")
