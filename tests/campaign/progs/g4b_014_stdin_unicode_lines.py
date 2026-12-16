import sys
data = sys.stdin.read()
lines = data.split("\n")
if data.endswith("\n"):
    lines = lines[:-1]
n = 0
for line in lines:
    if line == "":
        break
    L = len(line)
    print("%d: len %d first <%s> last <%s> mid <%s>" % (n, L, line[0], line[L - 1], line[1:4]))
    print("   rev <%s> idx %d %d count %d o %d" % (line[::-1], line.find("😀"), line.find("é"), line.count("😀"), line.count("o")))
    pieces = line.split("😀")
    print("   pieces %d back %s swap <%s>" % (len(pieces), "true" if "😀".join(pieces) == line else "false", line.replace("😀", "[e]")))
    n += 1
print("lines", n)
