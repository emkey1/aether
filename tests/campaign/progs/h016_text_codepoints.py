def b(x): return "true" if x else "false"
s = "aé日\U0001F600b"
e = "\U0001F600x\U0001F389"
ix = "\xe9AA"
print(len(s), len(e), len(ix), ix)
print("|".join([s[0], s[1], s[2], s[3], s[4]]))
print("|".join([e[0], e[1], e[2], e[0:2], e[1:], e[::-1]]))
print(e.find("x"), e.find("\U0001F389"), e.count("\U0001F600"), b("\U0001F389x" in e))
print(e.replace("x", "X"), ord(e[0]), chr(127881), b(chr(127881) == e[2]))
print(b(e.startswith("\U0001F600")), b(e.endswith("\U0001F389")), e.split("x")[1], e.replace("\U0001F600", "<>"))
print("tab[\t] q[\"] bs[\\] q2[\\q]")
print(1, b(True), b(False), 2)
