# Model of read_lines from full:2440 (no files are written here: the twin runs in progs/).
def read_lines(s):
    if s == "":
        return []
    parts = s.split("\n")
    if s.endswith("\n"):
        parts = parts[:-1]
    out = []
    for i, p in enumerate(parts):
        ended = i < len(parts) - 1 or s.endswith("\n")
        out.append(p[:-1] if ended and p.endswith("\r") else p)
    return out
def show(tag, xs):
    print(tag + " " + str(len(xs)) + ":" + "".join("<%d>" % len(x) for x in xs))
show("nl", read_lines("\n"))
show("nl2", read_lines("\n\n"))
show("crlf", read_lines("a\r\n\r\nbc\r\n"))
show("cr", read_lines("x\ry\nz\r"))
show("sp", read_lines("  \t\n end "))
print("|".join(read_lines("p\nq\r\nr")))
print("true 0 0")
show("new", read_lines("ab\n\n"))
print("z", len(read_lines("z")))
big = "ab" * 50000 + "\n" + "é" * 3000
bl = read_lines(big)
print(len(bl), len(bl[0]), len(bl[1]), "true")
print("true false", len(big))
print("false false 0 true true true 0 false")
print(0, "false", 3, "true", "bc")
