m = [[1, 2, 3, 4], [5, 6, 7, 8], [9, 10, 11, 12], [13, 14, 15, 16]]
def transpose(m):
    n = len(m)
    for i in range(n):
        for j in range(i + 1, n):
            m[i][j], m[j][i] = m[j][i], m[i][j]
def revrow(r):
    r.reverse()
def rotate(m):
    transpose(m)
    for r in m: revrow(r)
rotate(m)
print("once:")
for r in m: print(" ".join(map(str, r)))
rotate(m)
print("twice:")
for r in m: print(" ".join(map(str, r)))
print(f"corner sum={m[0][0]+m[0][-1]+m[-1][0]+m[-1][-1]}")
