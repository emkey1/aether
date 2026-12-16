def mz(xs):
    nz = [x for x in xs if x != 0]
    z = len(xs) - len(nz)
    xs[:] = nz + [0] * z
    return z
arrs = [[0, 4, 0, 0, 7, 2, 0, 9], [5, 0, -3, 8], [1, 2, 3]]
ms = [mz(a) for a in arrs]
for a, m in zip(arrs, ms):
    print(",".join(map(str, a)) + f" moved={m}")
