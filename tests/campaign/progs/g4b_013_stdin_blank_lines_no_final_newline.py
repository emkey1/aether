import sys
data = sys.stdin.read()
lines = data.split("\n")
if data.endswith("\n") or data == "":
    lines = lines[:-1]
pos = 0
def read_line():
    global pos
    if pos >= len(lines):
        return ""
    pos += 1
    return lines[pos - 1]
def read_all_stdin():
    global pos
    out = "".join(l + "\n" for l in lines[pos:])
    pos = len(lines)
    return out
got = []
line = read_line()
while line != "":
    got.append(line)
    line = read_line()
rest = read_all_stdin()
parts = rest.split("\n")
print("loop read %d: %s" % (len(got), "|".join(got)))
print("rest %d ends with newline %s pieces %d" % (len(rest), "true" if rest.endswith("\n") else "false", len(parts)))
for i, p in enumerate(parts):
    print("%d <%s> %d" % (i, p, len(p)))
print("after: [%s] [%s]" % (read_line(), read_all_stdin()))
