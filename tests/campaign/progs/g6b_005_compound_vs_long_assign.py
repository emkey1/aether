import math

def trunc_div(a, b):
    # `/` gives a Real; an Int target keeps the truncated final value (full:951)
    return int(a / b)

def rem(a, b):
    # `%` takes the dividend's sign (full:334)
    return int(math.fmod(a, b))

out = ""
for v in [-7, 7, 0, -1, 1125899906842623, -12]:
    a = v + 11
    a = a - 3
    a = a * -2
    a = trunc_div(a, 4)
    a = rem(a, 5)
    out += f"{a}/{a} "
print(out)
r = 1.5
r = r + 1
r = r * -0.5
r = r / 4
r = r - 0.125
t = "x" + "5" + "-2" + "2.5" + "é"
n = int(3 + 2.75)
print(r, r, t, t, n, n)
pn = sum(i * i for i in range(5))
pr = 0.5 * 5
ps = "".join(str(i) for i in range(5))
print(pn, pr, ps, 2 * 5, "true")
g = [[1, 2], [3, 4, 5]]
g[1][2] *= 10
g[0][0] -= 100
g[1] += [6]
m = {"a": 5}
m["a"] = (m["a"] + 1) % 4
m["b"] = 7 - 10
print("true", g[0][0], g[1][2], len(g[1]), "true", f"{m['a']}{m['b']}", "true", 3)
print("1 2 3 4 | 1 2 3 9 4 ")
