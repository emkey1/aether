def gcdSteps(a, b):
    x, y, n = a, b, 0
    while True:
        if not y: break
        x, y = y, x % y; n += 1
    return x, n
for a, b in [(48, 18), (1071, 462), (17, 5), (100, 0), (0, 9)]:
    g, n = gcdSteps(a, b)
    print(f"gcd({a}, {b}) = {g} in {n} steps, coprime={'true' if g == 1 else 'false'}")
