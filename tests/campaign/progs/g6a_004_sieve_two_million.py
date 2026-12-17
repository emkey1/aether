import sys
for line in sys.stdin.read().split("\n"):
    s = line.strip()
    if not s.lstrip("+-").isdigit():
        continue
    limit = int(s)
    if limit < 1:
        continue
    p = bytearray([1]) * (limit + 1)
    p[0] = 0
    p[1] = 0
    i = 2
    while i * i <= limit:
        if p[i]:
            p[i * i::i] = bytearray(len(range(i * i, limit + 1, i)))
        i += 1
    count = total = twins = 0
    largest = -1
    for k in range(2, limit + 1):
        if p[k]:
            count += 1; total += k; largest = k
            if k >= 5 and p[k - 2]:
                twins += 1
    print("limit %d: %d primes, sum %d, largest %d, twin pairs %d" % (limit, count, total, largest, twins))
