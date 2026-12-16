print("".join("%d " % i for i in range(0, 10, 3)) + "|")
print("".join("%d " % i for i in range(10, 0, -3)) + "|")
print("|")
print("".join("%d " % i for i in range(-3, 3, 2)) + "|")
print("".join("%d " % i for i in range(0, 10, 4)) + "|")
print("".join("%d " % i for i in range(10, -1, -5)) + "|")
print("|zero")
print("0 |")
out = ""
for i in range(5):
    if i == 1: continue
    if i == 4: break
    for j in range(0, 5, 2):
        if j == 2: continue
        out += "%d%d " % (i, j)
print(out + "|")
print("c1 c3 |")
print(5)
print("9223372036854775805 9223372036854775806 |")
