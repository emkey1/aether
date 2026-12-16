def isp(n):
    if n < 2:
        return False
    i = 2
    while i * i <= n:
        if n % i == 0:
            return False
        i += 1
    return True
primes = []
for p in range(60):
    if isp(p):
        primes += [p]
twins = []
for p in range(60):
    if isp(p) and p + 2 < 60 and isp(p + 2):
        twins += [p, p + 2]
print(f"primes ({len(primes)}): " + " ".join(map(str, primes)))
print("twins: " + " ".join(map(str, twins)))
print(f"sum={sum(primes)}")
