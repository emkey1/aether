values = [4, 11, 7, 15, 2, 9, 11, 6, 3]
for t in [13, 22, 18, 5, 30, 20, 6]:
    seen = {}
    ans = None
    for j, v in enumerate(values):
        if t - v in seen:
            ans = (seen[t - v], j)
            break
        if v not in seen:
            seen[v] = j
    if ans:
        print(f"{t}: {ans[0]} {ans[1]}")
    else:
        print(f"{t}: none")
