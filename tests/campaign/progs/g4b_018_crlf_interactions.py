# read_lines modelled on full:2445 (no files are written here: the twin runs in progs/).
def read_lines(s):
    if s == "":
        return []
    parts = s.split("\n")
    term = s.endswith("\n")
    if term:
        parts = parts[:-1]
    out = []
    for i, p in enumerate(parts):
        ended = i < len(parts) - 1 or term
        out.append(p[:-1] if ended and p.endswith("\r") else p)
    return out
def show(tag, s):
    ls = read_lines(s)
    print("%s %d:%s" % (tag, len(ls), "".join(" <%s>" % l.replace("\r", "^M") for l in ls)))
cases = ["\r\n", "\r\n\r\n", "a\r\r\n", "a\rb\r\nc", "\n\r\n\n", "x\r\ny", "tab\t \r\n  \r\nend  ", "\r\n\n\r\nz"]
for i, c in enumerate(cases):
    show("case%d" % i, c)
m = "a\r\nb\r\n" + "c\nd" + "\r\ne"
show("mixed", m)
print("whole %d cr %d lf %d" % (len(m), m.count("\r"), m.count("\n")))
print("split crlf %d lines %d joined %s" % (len(m.split("\r\n")), len(read_lines(m)), "+".join(read_lines(m))))
