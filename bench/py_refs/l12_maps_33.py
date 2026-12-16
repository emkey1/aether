from bisect import bisect_left
ids = [3, 8, 8, 15, 23, 23, 23, 42, 57, 61]
found = 0
for q in [23, 5, 61, 42, 8, 100, 3]:
    i = bisect_left(ids, q)
    if i < len(ids) and ids[i] == q:
        print(f"{q}: index {i}")
        found += 1
    else:
        print(f"{q}: missing")
print(f"found={found}")
