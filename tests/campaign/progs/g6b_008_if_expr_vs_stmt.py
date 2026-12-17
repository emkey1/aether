MIN = -2**63
def grade(s):
    if s >= 90:
        return "A"
    if s >= 80:
        return "B"
    if s > MIN:
        return "C"
    return "MIN"
print("".join(grade(s) * 4 + " " for s in [100, 90, 89, 80, 79, 0, -1, 2**63 - 1, MIN]))
ys = [5, 6, 7]
s = 0
calls = 0
text = ""
r = 0.0
for i in range(-2, 4):
    flag = i % 2 == 0
    calls += 1
    s += (i if flag else -i * 10) + (ys[2] if i > 0 else ys[0])
    text += "e" if flag else ("n" if i < 0 else "o")
    r += max(1.5 if flag else -0.5, 0.25)
print(s, s, calls, calls, text, text, r, r)
print("true", 2, "true")
