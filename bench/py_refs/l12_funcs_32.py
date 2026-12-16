def toF(c): return c * 9 / 5 + 32
def describe(f):
    if f < 32: return "(freezing)"
    if f < 70: return "(cool)"
    if f < 90: return "(warm)"
    return "(hot)"
rs = [-5.0, 0.0, 12.5, 21.0, 30.5, 38.0]
for c in rs:
    f = toF(c)
    print(f"{c:.1f} C = {f:.1f} F {describe(f)}")
print(f"warm readings: {sum(1 for c in rs if toF(c) >= 70)}")
print(f"span F: {toF(rs[-1]) - toF(rs[0]):.1f}")
