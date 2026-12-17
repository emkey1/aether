def path_len(lo, hi, target):
    steps = 0
    while lo <= hi:
        mid = (lo + hi) // 2
        steps += 1
        if target < mid:
            hi = mid - 1
        elif target == mid:
            break
        else:
            lo = mid + 1
    return steps
n = 131071
print((1 + n) // 2, 17, 65536, n, n * (n + 1) // 2, "true")
print(100000, 1, 99999, "true", path_len(1, n, 77777))
