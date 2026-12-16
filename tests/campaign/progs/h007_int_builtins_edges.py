import math
def b(x): return "true" if x else "false"
MIN, MAX = -(1 << 63), (1 << 63) - 1
print(math.factorial(0), math.factorial(1), math.factorial(20))
def fib(n):
    a, c = 0, 1
    for _ in range(n): a, c = c, a + c
    return a
print(fib(0), fib(1), fib(2), fib(92))
print(b(True), b(False), b(True), b(False))
print(MAX, 0, 1)
print(MIN, MAX, MIN)
print(12, 0, 0, 0, 5)
print(MIN, b(True), 0, b(False), 42, b(True), 0, b(False))
print(7, b(True), 7, b(True), 0, b(False))
# clamp with lo > hi returns lo (guide line 971)
print(3, 1, 2, 3)
print("0", "1000000", -3, MIN + 1)
