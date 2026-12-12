cnt = 0
def swapAt(a, i, j):
    global cnt
    cnt += 1
    a[i], a[j] = a[j], a[i]
a = [2, 0, 2, 1, 1, 0, 0, 2, 1, 0]
lo, mid, hi = 0, 0, len(a) - 1
while mid <= hi:
    if a[mid] == 0:
        swapAt(a, lo, mid); lo += 1; mid += 1
    elif a[mid] == 1:
        mid += 1
    else:
        swapAt(a, mid, hi); hi -= 1
print(f"swaps={cnt}")
print("".join("RWB"[x] for x in a))
