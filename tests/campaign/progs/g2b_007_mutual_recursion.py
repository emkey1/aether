import sys
sys.setrecursionlimit(100000)
def F(n):
    return 1 if n == 0 else n - M(F(n - 1))
def M(n):
    return 0 if n == 0 else n - F(M(n - 1))
b = lambda x: "true" if x else "false"
print(b(True), b(7 % 2 == 0), b(True), b(True), b(True))
print("".join("%d " % F(i) for i in range(15)))
print("".join("%d " % M(i) for i in range(15)))
vals = [1 + 2 * 3, (1 + 2) * 3, 2 * (3 + (4 - 1) * 2) - 5, -(2 + 3) * -2, 7, 9 - 8 - 7]
print(" ".join(str(v) for v in vals))
s = "".join("i" if k % 2 == 0 else "o" for k in range(7))
print(s, 5001)
