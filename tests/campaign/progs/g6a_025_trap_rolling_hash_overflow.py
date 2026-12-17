import sys
LO, HI = -2**63, 2**63 - 1
lines = sys.stdin.read().split("\n")
n = 0
for line in lines:
    n += 1
    h = 0
    over = False
    for c in line:
        h = h * 31
        if h < LO or h > HI: over = True; break
        h = h + ord(c)
        if h < LO or h > HI: over = True; break
    if over: break
    b = (h % 16 + 16) % 16
    print("%3d %3d %d b%d x%X" % (n, len(line), h, b, h))
