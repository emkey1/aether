import re, math
def b(x): return "true" if x else "false"
def tpi(s):
    m = re.fullmatch(r" *([+-]?[0-9]+) *", s)
    if not m:
        return 0, False
    v = int(m.group(1))
    if v < -(1 << 63) or v > (1 << 63) - 1:
        return 0, False
    return v, True
def tpr(s):
    t = s.strip(" ")
    if not re.fullmatch(r"[+-]?([0-9]+\.?[0-9]*|\.[0-9]+)([eE][+-]?[0-9]+)?", t):
        return 0.0, False
    v = float(t)
    if math.isinf(v) or math.isnan(v):
        return 0.0, False
    return v, True
ints = ["+5", "--5", "+-5", "-0", "00042", " 7 ", "   ", "+", "-", "9223372036854775807", "-9223372036854775808", "-9223372036854775809", "9223372036854775808", "1_000", "1 2", "0x10", "12x", "x12"]
reals = ["-.5", "+1.5", "1.", "1e", "e5", "1e-3", "1.5.2", "", " 2.5 ", "1e308", "1e309", "-1e309", "4.9e-324", "0x1p3", "Infinity", "-inf", "NaN", "7", "-0.0", "2.5E+2"]
out = ""
for s in ints:
    n, ok = tpi(s)
    out += "[" + s + "]" + str(n) + ":" + b(ok) + " "
print(out)
out = ""
for s in reals:
    r, ok = tpr(s)
    out += "[" + s + "]" + repr(r) + ":" + b(ok) + " "
print(out)
