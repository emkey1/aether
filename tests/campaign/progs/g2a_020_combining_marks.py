def b(x): return "true" if x else "false"
mark = chr(769)
s = "cafe" + mark
pre = "caf" + chr(0xE9)
ws = [chr(0xE9), "e" + mark, "f", "e", "e" + mark + mark, "E" + mark]
def up(t): return "".join(c.upper() if "a" <= c <= "z" else c for c in t)
print(len(s), len(pre), b(s == pre), b(s[4] == mark), ord(s[4]), len(s))
print("[" + s[::-1] + "] [" + s[:4] + "] [" + s[3:] + "] [" + up(s) + "] [" + (mark + " x " + mark).strip(" ") + "]")
print(s.find(mark), (s + s).count(mark), b("e" in pre), b(s.startswith("cafe")), b(s.endswith(mark)), len((s + s).split(mark)))
print("[" + s.replace(mark, "") + "] [" + pre.replace(chr(0xE9), "e" + mark) + "]", b(pre.replace(chr(0xE9), "e" + mark) == s))
print("".join("<" + w + ":" + str(len(w)) + ">" for w in sorted(ws)))
print(b("e" + mark < chr(0xE9)), min(ws), max(ws), "[" + s.rjust(6) + "] [" + mark.rjust(2) + "]")
