def show(xs):
    return "[" + " ".join(str(x) for x in xs) + "]"

s1 = [1, 2, 3, 4, 5]
s1[1:4] = [s1[3], s1[2], s1[1]]
s2 = [1, 2, 3, 4, 5]
s2[0:2] = s2[3:]
print(0, show(s1), show(s2), show([1, 2, 3, 4, 5]), show([]))
print(show([10, 21, 22, 30]), "Bag", show([1]), show([0, 0, 0, 5]))
word = "héllo"
cuts = [0, 0, 0, 1, 1, 3, 2, 5, 5, 5, 3, 10, 7, 9, 4, 2]
for k in range(len(cuts) // 2):
    a, b = cuts[2 * k], cuts[2 * k + 1]
    line = ""
    for e in ["", "J", "ÅÅ"]:
        t = word[:a] + e + word[b:]
        line += f"{t}|{t} "
    print(line)
