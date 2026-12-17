p, k = 1, 0
while k < 100 and p > 0:
    p *= 7
    if p > 2**63 - 1:
        break
    k += 1
    if k % 5 == 0:
        print(k, p)
