seq = [31, 4, 15, 9, 26, 5, 35, 8, 9, 7, 9, 3, 15]
seen = {}
first = None
for v in seq:
    if v in seen:
        first = v
        break
    seen[v] = True
print(f"first repeat: {first}")
A = [2, 7, 1, 8, 2, 8, 18, 28]
B = [8, 28, 1, 9, 2, 33, 7, 1, 9]
sa = {v: True for v in A}
common = []
only = []
done = {}
for v in B:
    if v in done:
        continue
    done[v] = True
    if v in sa:
        common.append(v)
    else:
        only.append(v)
print("common: " + " ".join(map(str, common)))
print("only in B: " + " ".join(map(str, only)))
