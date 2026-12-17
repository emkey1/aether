import sys
lines = sys.stdin.read().split("\n")
pos = 0
def read_line():
    global pos
    if pos >= len(lines): return ""
    pos += 1; return lines[pos - 1]
def parse(line):
    fields = []; cur = ""; state = 0; i = 0
    while i < len(line):
        c = line[i]
        if state == 0:
            if c == '"' and cur == "": state = 1
            elif c == ",": fields.append(cur); cur = ""
            else: cur += c
        elif state == 1:
            if c == '"':
                if i + 1 < len(line) and line[i + 1] == '"': cur += '"'; i += 1
                else: state = 2
            else: cur += c
        else:
            if c == ",": fields.append(cur); cur = ""; state = 0
            else: return fields, "text after closing quote at %d" % i
        i += 1
    if state == 1: return fields, "unterminated quote"
    fields.append(cur)
    return fields, ""
def quote(f):
    if "," in f or '"' in f or f != f.strip(" \t\r\n\f\v"):
        return '"' + f.replace('"', '""') + '"'
    return f
hdr, _ = parse(read_line()); cols = len(hdr)
print("columns %d: %s" % (cols, " | ".join(hdr)))
row = 0
line = read_line()
while line != "":
    row += 1
    f, err = parse(line)
    if err: print("%d: error: %s" % (row, err))
    else:
        note = "" if len(f) == cols else " (expected %d)" % cols
        print("%d: %d%s %s" % (row, len(f), note, "".join("<" + x + ">" for x in f)))
        print("   => " + ",".join(quote(x) for x in f))
    line = read_line()
print("rows %d" % row)
