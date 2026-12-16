def b(x): return "true" if x else "false"
src = "aé\U0001F600é日 z"
built = "".join(src[i % len(src)] for i in range(2000))
rev = src[::-1]
up = "".join(c.upper() if "a" <= c <= "z" else c for c in src)
print(len(built), b(True), b(True), built[1995:])
print("[" + rev + "]", b(True), "[" + up + "]", b(True))
print(len(src), len(src), len(src), len(src), len(src))
print("[][][" + "\U0001F600" * 3 + "][]", 10000)
def pl(s, w): return " " * max(w - len(s), 0) + s
def pr(s, w): return s + "." * max(w - len(s), 0)
print("[" + pl("日本", 5) + "][" + pl("abcdef", 3) + "][" + pr("é", 4) + "][" + pr("", 0) + "][" + pl("\U0001F600", 2) + "]")
print("[" + "false" + "]")
