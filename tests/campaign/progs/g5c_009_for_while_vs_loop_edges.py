def seq(a, b, s):
    if s == 0:
        return "[]"
    return "[" + "".join(str(i) + " " for i in range(a, b, s)) + "]"
for c in [[5, 5, 1], [5, 0, 1], [0, 5, 0], [0, 5, -1], [9, -3, -4], [0, 10, 3], [-2, 3, 2], [10, 0, -10]]:
    s = seq(*c)
    print(s, s)
# counter changed in the body: the next pass steps from what it holds
f3 = ""
p = 0
while p < 9:
    f3 += str(p)
    p = p + 2
    p += 1
f4 = "".join(str(i) + "," for i in range(20, 0, -4) if i != 12)
print("[][] 3 3 6 6", f3, f3, f4, f4)
word = "añb😀"
rev = word[::-1]
pairs = sum(min(w, 9) + 1 for w in range(4))
t = 0
while True:
    t += 3
    if t > 10:
        break
print(rev, rev, pairs, pairs, t, t)
