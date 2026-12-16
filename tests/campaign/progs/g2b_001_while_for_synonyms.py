i = 0
total = 0
while i < 5:
    total += i
    i += 1
print("while", i, total)
print("for-step", sum(range(0, 10, 3)))
print("for-down " + "".join(str(k) for k in range(5, 0, -2)))
print("for-each", sum(len(w) for w in ["a", "bb", "ccc"]))
chars = ""
for c in "héllo":
    chars = c + chars
print("for-text " + chars)
n = 10
while n > 0:
    n -= 3
    if n == 4:
        continue
    total += n
print("while-paren", n, total)
print("while-true", 3)
pairs = 0
for a in range(4):
    b = a
    while b < 4:
        b += 1
        if b == 2:
            continue
        pairs += 1
print("nested", pairs)
print("empty", 0)
