import sys
all_ = sys.stdin.read().split("\n")
width = int(all_[0])
def words(line):
    return [p for p in line.replace("\t", " ").split(" ") if p != ""]
def fill(ws):
    lines = []; cur = []; used = 0
    for w in ws:
        if cur and used + 1 + len(w) > width:
            lines.append(cur); cur = []; used = 0
        used = len(w) if not cur else used + 1 + len(w)
        cur.append(w)
    if cur: lines.append(cur)
    return lines
def justify(ws):
    if len(ws) == 1: return ws[0]
    letters = sum(len(w) for w in ws); gaps = len(ws) - 1; spaces = width - letters
    out = ""
    for i, w in enumerate(ws):
        out += w
        if i < gaps:
            n = int(spaces / gaps) if spaces >= 0 else -(-spaces // gaps)
            n = abs(spaces) // gaps * (1 if spaces >= 0 else -1)
            r = abs(spaces) % gaps * (1 if spaces >= 0 else -1)
            if i < r: n += 1
            out += " " * n
    return out
para = 0
def emit(ws):
    lines = fill(ws)
    print("-- paragraph %d: %d words, %d lines" % (para, len(ws), len(lines)))
    for ln in lines:
        t = " ".join(ln); print(t + " " * (width - len(t)) + "|")
    for i, ln in enumerate(lines):
        print(" ".join(ln) if i == len(lines) - 1 else justify(ln))
acc = []
for line in all_[1:]:
    ws = words(line)
    if not ws:
        if acc: para += 1; emit(acc); acc = []
    else: acc += ws
if acc: para += 1; emit(acc)
print("paragraphs %d width %d" % (para, width))
