N = 6
sols = []
def solve(cols):
    r = len(cols)
    if r == N:
        sols.append(list(cols))
        return
    for c in range(N):
        ok = True
        for rr, cc in enumerate(cols):
            if cc == c or abs(cc - c) == r - rr:
                ok = False
                break
        if ok:
            solve(cols + [c])
solve([])
print(f"solutions={len(sols)}")
print("first: " + " ".join(map(str, sols[0])))
