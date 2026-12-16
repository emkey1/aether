import sys
data = sys.stdin.read()
lines = data.split("\n")
if data.endswith("\n"):
    lines = lines[:-1]
pos = 0
def read_line():
    global pos
    if pos >= len(lines):
        return ""
    pos += 1
    return lines[pos - 1]
n = int(read_line())
total = 0; best = ""; best_score = -1; k = 0
for i in range(n):
    name, sc = read_line().split(",")
    sc = int(sc)
    total += sc
    if sc > best_score:
        best_score = sc; best = name
    if name.startswith("k"):
        k += 1
    if i == n // 2:
        print("mid %s=%s true" % (name, sc))
print("records %d total %d best %s %d k %d" % (n, total, best, best_score, k))
marker = read_line()
rest = "".join(l + "\n" for l in lines[pos:])
parts = rest.split("\n")
print("marker [%s] rest lines %d long %d %d" % (marker, len(parts) - 1, len(parts[-2]), rest.count("é")))
