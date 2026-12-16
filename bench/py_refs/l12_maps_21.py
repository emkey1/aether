vals = [42, 32, 23, 52, 25, 47, 51, 4, 91, 33, 29, 7]
b = [[] for _ in range(10)]
for v in vals:
    b[v // 10].append(v)
for i in range(10):
    if b[i]:
        print(f"bucket {i}: " + " ".join(map(str, b[i])))
out = []
for i in range(10):
    out += sorted(b[i])
print("sorted: " + " ".join(map(str, out)))
