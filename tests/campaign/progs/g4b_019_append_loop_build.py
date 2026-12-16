def piece(i):
    if i % 7 == 0: return "\n"
    if i % 5 == 0: return "part%d-" % i
    if i % 3 == 0: return "😀" * (i % 4 + 1) + "\n"
    return "line %d\n" % i
def read_lines(s):
    if s == "": return []
    parts = s.split("\n")
    if s.endswith("\n"): parts = parts[:-1]
    return parts
s = ""
for i in range(300):
    s += piece(i)
    if i % 60 == 59:
        ls = read_lines(s)
        print("%d: lines %d chars %d last <%s>" % (i, len(ls), len(s), ls[-1]))
al = read_lines(s)
print("total %d empty %d joined %d first <%s> %s" % (len(al), sum(1 for l in al if l == ""), sum(1 for l in al if "-" in l), al[0], al[1]))
print("0 true false %d" % len(al))
print("true 0")
print("truncated true 0 0")
print("x 1 true false")
