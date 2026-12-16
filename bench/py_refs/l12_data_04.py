rows = [[1]]
for i in range(1, 7):
    p = rows[-1]
    rows.append([1] + [p[j-1] + p[j] for j in range(1, i)] + [1])
def enc(v):
    if isinstance(v, list): return '[' + ','.join(enc(x) for x in v) + ']'
    return str(v)
print(enc(rows))
print(enc([sum(r) for r in rows]))
print(enc(rows[6][2:5]))
