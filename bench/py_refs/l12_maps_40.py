from bisect import bisect_left
ids = [1004, 1010, 1011, 1027, 1050, 1063, 1100]
for q in [1027, 1000, 1063, 1064, 1200, 1004]:
    i = bisect_left(ids, q)
    if i < len(ids) and ids[i] == q:
        print(f"{q}: shipped (position {i})")
    else:
        print(f"{q}: not shipped (insert at {i})")
