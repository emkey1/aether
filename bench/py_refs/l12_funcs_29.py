def solve(n, placed, sols):
    r = len(placed)
    if r == n:
        sols.append(list(placed)); return
    for c in range(n):
        if all(c != pc and abs(c - pc) != r - pr for pr, pc in enumerate(placed)):
            solve(n, placed + [c], sols)
for n in range(4, 9):
    s = []; solve(n, [], s)
    print(f"{n} queens: {len(s)} solutions")
s = []; solve(6, [], s)
print("first for 6:" + "".join(f" {c}" for c in s[0]))
