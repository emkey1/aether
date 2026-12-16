parent = [-1, 0, 0, 1, 1, 2, 4, 4, 6]
paths = []
for i in range(9):
    if parent[i] < 0:
        paths.append([i])
    else:
        paths.append(paths[parent[i]] + [i])
for i in range(9):
    print(f"{i}: " + "-".join(map(str, paths[i])))
print(f"deepest depth: {max(len(p) - 1 for p in paths)}")
haschild = set(p for p in parent if p >= 0)
print("leaves: " + " ".join(str(i) for i in range(9) if i not in haschild))
