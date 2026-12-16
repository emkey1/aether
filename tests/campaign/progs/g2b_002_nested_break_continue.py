out = []
for i in range(4):
    for j in range(4):
        if j > i:
            break
        out.append("%d%d " % (i, j))
print("".join(out) + "|")
xs = [1, 2, 3, 4, 5, 6]
r = 0
s = ""
while r < 10:
    r += 1
    if r % 2 == 0:
        continue
    if r > 7:
        break
    for x in xs:
        if x % 3 == 0:
            continue
        if x > r:
            break
        s += str(x)
    s += ";"
print(s + "|" + str(r))
s = ""
for i in range(10, 0, -2):
    if i == 6:
        continue
    while True:
        if i < 4:
            break
        s += "%d " % i
        break
print(s + "|")
count = 0
for a in range(3):
    for b in range(3):
        if b == 2:
            break
        for c in range(3):
            if c == 1:
                continue
            count += a + 1
print(count)
got = ""
for ch in "ab#cd":
    if ch == "#":
        break
    elif ch == "b":
        continue
    else:
        got += ch
print(got)
print(5)
m = {"x": 1, "skip": 2, "y": 3, "stop": 4, "z": 5}
seen = ""
for key in m:
    if key == "skip":
        continue
    if key == "stop":
        break
    seen += key
    for t in range(m[key]):
        if t == 2:
            break
        seen += "+"
print(seen)
s = ""
outer = 0
while outer < 3:
    outer += 1
    inner = 0
    while inner < 10:
        inner += 1
        if inner == outer:
            continue
        if inner > outer + 1:
            break
        s += "%d:%d " % (outer, inner)
print(s + "|")
