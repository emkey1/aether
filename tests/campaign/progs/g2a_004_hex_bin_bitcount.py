M = (1 << 64) - 1
def hx(n, d=0):
    return format(n & M, "X").rjust(max(d, 0), "0")
def bn(n, d=0):
    return format(n & M, "b").rjust(max(d, 0), "0")
def bc(n):
    return bin(n & M).count("1")
minInt = -(1 << 63)
ns = [0, 1, 10, 255, 256, 4095, 65535, 1 << 32, -1, -2, -256, minInt, (1 << 63) - 1, 0x0123456789abcdef]
ds = [0, 1, 2, 4, 8, 17, 20, -5]
for n in ns:
    out = hx(n) + " " + bn(n) + " " + str(bc(n))
    for d in ds:
        out += " " + hx(n, d) + "/" + str(len(bn(n, d)))
    print(out)
print(bn(5, 8), bn(0, 3), bn(-1, 70), hx(-1, 18))
print(bc(0), bc(-1), bc(minInt), bc((1 << 63) - 1), bc(0xff ^ -1))
