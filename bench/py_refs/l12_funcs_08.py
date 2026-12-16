def partition(a, lo, hi):
    p = a[hi]; i = lo
    for j in range(lo, hi):
        if a[j] < p:
            a[i], a[j] = a[j], a[i]; i += 1
    a[i], a[hi] = a[hi], a[i]
    return i
def qs(a, lo, hi):
    if lo >= hi: return 0
    p = partition(a, lo, hi)
    return 1 + qs(a, lo, p - 1) + qs(a, p + 1, hi)
data = [38, 27, 43, 3, 9, 82, 10]
c = list(data)
print(f"first pivot at {partition(c, 0, len(c)-1)}")
n = qs(data, 0, len(data) - 1)
print("sorted:" + "".join(f" {x}" for x in data))
print(f"partitions={n}")
