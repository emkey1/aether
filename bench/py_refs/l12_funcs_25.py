def slide(row):
    nz = [v for v in row if v != 0]
    out = []; pts = 0; i = 0
    while i < len(nz):
        if i + 1 < len(nz) and nz[i] == nz[i + 1]:
            out.append(nz[i] * 2); pts += nz[i] * 2; i += 2
        else:
            out.append(nz[i]); i += 1
    out += [0] * (4 - len(out))
    row[:] = out
    return pts
tot = 0
for r in [[2, 2, 2, 2], [0, 4, 0, 4], [2, 0, 2, 4], [8, 4, 2, 2], [0, 0, 0, 2]]:
    tot += slide(r)
    print(" ".join(map(str, r)))
print(f"score={tot}")
