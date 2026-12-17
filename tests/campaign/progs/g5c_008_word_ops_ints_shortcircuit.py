import sys
MAXI = 2**63 - 1
MINI = -2**63
t = lambda v: "true" if v else "false"
for n in [0, 1, -1, 7, MAXI, MINI]:
    print(n, t(n == 0) + t(n == 0), n ^ -1, n ^ -1, n ^ 5, "true")
trace = []
def side(tag, v):
    trace.append("[" + tag + "]")
    return v
r1 = False and side("a", True)
r2 = False and side("b", True)
r3 = True or side("c", True)
r4 = True or side("d", True)
r5 = (True and side("e", False)) or side("f", True)
r6 = side("g", False) or (side("h", False) and side("i", True))
r7 = (not side("j", True)) and side("k", True)
print("".join(trace))
print(t(r1), t(r2), t(r3), t(r4), t(r5), t(r6), t(r7))
k = 0
while k < 10 and not (k * k > 30):
    k += 1
print(k, k, MAXI // 2, t(any(v < 0 and (v ^ -1) > 0 for v in [0, 1, -1, 7, MAXI, MINI])))
