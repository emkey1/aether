def b(v):
    return "true" if v else "false"

m = {"": 0, "a": 1, "é": 2, "A": 3}
del m["a"]
m["b"] = 4
m["a"] = 5
out = ""
for k in ["", "a", "A", "é", "e", "b", "zz", " "]:
    p = k in m
    out += b(p) * 3 + b(not p) * 3 + "false" + str(m[k] if p else -9) + ";"
print(out)
print("true", "true", len(m))
mi = {0: "z", -1: "m", 2**63 - 1: "max", -2**63: "min"}
del mi[0]
out = ""
for k in [0, -1, 1, 2**63 - 1, -2**63, 2]:
    p = k in mi
    out += b(p) + b(p) + b(not p) + mi.get(k, "?") + ";"
print(out)
xs = [4, -2, 4, 0, 17]
out = ""
for v in [4, -2, 0, 17, 5, -4]:
    p = v in xs
    out += b(p) * 4 + "false" + "-1" + ";"
print(out)
s = "banana, bär"
out = ""
for t in ["an", "ana", "b", "ä", "x", "r", "banana, bär!", ","]:
    p = t in s
    out += b(p) * 3 + str(s.find(t)) + str(s.count(t)) + ";"
print(out)
words = ["", "x", "x y"]
print("true" + "false" + "2" + "1")
