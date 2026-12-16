def collatz(start, path):
    def record(v): path.append(v)
    n = start; steps = 0
    record(n)
    while n != 1:
        n = n // 2 if n % 2 == 0 else 3 * n + 1
        steps += 1
        record(n)
    return steps
for s in [6, 7, 1]:
    p = []
    st = collatz(s, p)
    print(f"{s} ({st} steps):" + "".join(f" {v}" for v in p))
    print(f"peak={max(p)} length={len(p)}")
