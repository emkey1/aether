BASE = 7
SCALE = 2.5
later = BASE * 3
print("run", BASE - BASE + BASE, -BASE, later)
print("qr", (BASE * 10 + 3) // 4, (BASE * 10 + 3) % 4)
print("mid", later)
hits = sum(k * k for k in range(1, 5))
def fib(n):
    return n if n < 2 else fib(n - 1) + fib(n - 2)
print("hits", hits, "fib", fib(BASE + 3))
print("inner", SCALE * 4.0)
print("".join(str(i) + "," for i in range(10, 0, -3)))
