a = [1, 4, 9, 12, 20]
b = [2, 3, 9, 15, 21, 22, 30]
i = j = 0
out = []
comp = 0
while i < len(a) and j < len(b):
    comp += 1
    if a[i] <= b[j]:
        out.append(a[i]); i += 1
    else:
        out.append(b[j]); j += 1
out += a[i:] + b[j:]
print("merged: " + " ".join(map(str, out)))
print(f"length={len(out)}")
print(f"comparisons={comp}")
