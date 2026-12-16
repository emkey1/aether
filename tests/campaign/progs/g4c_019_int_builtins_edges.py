mx, mn = 2**63 - 1, -2**63

def tdiv(a, b):
    q = abs(a) // abs(b)
    return q if (a < 0) == (b < 0) else -q

def tmod(a, b):
    # the dividend's sign
    m = abs(a) % abs(b)
    return -m if a < 0 else m

def fact(n):
    p = 1
    for i in range(2, n + 1):
        p *= i
    return p

def fib(n):
    a, b = 0, 1
    for _ in range(n):
        a, b = b, a + b
    return a

def b(v):
    return "true" if v else "false"

def bits(n):
    return bin(n & (2**64 - 1)).count("1")

print(b(mn % 2 != 0), b(mx % 2 != 0), b(-1 % 2 != 0), b(0 % 2 != 0), b(-2 % 2 != 0), b((mn + 1) % 2 != 0))
print(fact(0), fact(1), fact(20), fib(0), fib(1), fib(2), fib(92))
print(abs(mx), abs(mn + 1), abs(-0), bits(-1), bits(mn), bits(mx), bits(0))
print(tmod(mn, -1), tdiv(mn, 1), tmod(mn, 1), tmod(mx, 2), tmod(mn, 2), tmod(mn, mx), tmod(mx, mn), tdiv(mn, mx))
print(tdiv(-7, 2), tdiv(7, -2), tmod(-7, -2), tmod(7, -2), tmod(-7, 2), tmod(mn, 10), tdiv(mn, 10))
