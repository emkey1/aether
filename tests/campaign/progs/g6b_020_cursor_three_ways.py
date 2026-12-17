def words(s):
    out = ""
    pos = 0
    while pos < len(s):
        w = ""
        while pos < len(s) and s[pos] != " ":
            w += s[pos]
            pos += 1
        pos += 1
        out += "<" + w + ">"
    return out

for line in ["hello world", "a", "", "one  two", "x y z ", " lead"]:
    w = words(line)
    print(f"[{line}] {w} {w} {w} true 0")

def total(e):
    pos = 0
    def number():
        nonlocal pos
        v = 0
        while pos < len(e) and e[pos].isdigit():
            v = v * 10 + int(e[pos])
            pos += 1
        return v
    t = number()
    while pos < len(e) and e[pos] == "+":
        pos += 1
        t += number()
    return t

print("".join(f"{total(e)}/{total(e)} " for e in ["12+30+0", "7", "", "1+2+3+44", "9223372036854775807", "0+0+", "5+x"]))
