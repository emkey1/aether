MAX, MIN = 2**63 - 1, -2**63
mi = {}
step = 0
for k in [5, -3, 0, 12, 5, MAX, MIN, -3, 100, 0]:
    step += 1
    mi[k] = mi.get(k, 0) * 10 + step
del mi[12]
del mi[5]
mi[5] = -1
mi[12] = 12

def show(m):
    return "{" + ", ".join(f'"{k}": {v}' for k, v in m.items()) + "}"

print(show(mi))
print(show(mi))
print(len(mi), len(mi))
print("true true")
line = "".join(f"{k}={v} " for k, v in mi.items())
print(line)
print(line)
print("".join(f"{k} " for k in sorted(mi)))
print("".join(f"{k} " for k in sorted(str(k) for k in mi)))
def tdiv(a, b):
    q = abs(a) // abs(b)
    return q if (a >= 0) == (b >= 0) else -q

for k in list(mi):
    mi[tdiv(k, 4)] = mi[k] + 1000
print(show(mi))
print(show(mi))
print(mi.get(MIN, 7), mi.get(MIN, 7), mi.get(4, 7), mi.get(4, 7))
print(("true" if 3 in mi else "false") * 2, "true", "true", "false")
