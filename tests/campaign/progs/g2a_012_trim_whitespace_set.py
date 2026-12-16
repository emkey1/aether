def b(x): return "true" if x else "false"
WS = " \t\n\r\x0c\x0b"
ff = "\x0c"
vt = "\x0b"
texts = ["", " ", "\t\n\r", ff + vt + "x" + vt + ff, "  a  b  ", "\r\n\U0001F600 \t", "é ", " ́", "x", "\t\tmid\tdle\t\t", ff]
def isp(s): return len(s) > 0 and all(c in WS for c in s)
for s in texts:
    t = s.strip(WS)
    print("[" + t + "]" + str(len(t)), b(True), b(isp(s)), b(t.strip(WS) == t))
print(b(isp(ff)), b(isp(vt)), b(isp(" \t")), b(isp("")), b(isp(" ")), len((" " * 1000 + "z" + "\n" * 1000).strip(WS)))
