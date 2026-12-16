strs = [[]]
for _ in range(5):
    nxt = []
    for s in strs:
        nxt.append(s + [0])
        if not s or s[-1] != 1:
            nxt.append(s + [1])
    strs = nxt
strs.sort()
for s in strs:
    print("".join(map(str, s)))
print(f"count={len(strs)}")
print(f"ones={sum(sum(s) for s in strs)}")
