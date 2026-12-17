s = "abcde" * 200000
n = len(s)
t = s + "XYZ"
m = ""
b = lambda x: "true" if x else "false"
print(n, len(t), len(m), "[" + m + "]")
print(s[:4], s[999995:], s[999998:2000000], "[" + s[1000000:] + "]", "[" + "" + "]", s[500001:500004])
print(t.find("XYZ"), t.find("eXY"), t.find("ZZ"), s.find("eab"), s.find("abcdea"))
print(s.count("ab"), s.count("ea"), 0, t.count("dea"), ("aa" * 250000).count("aaa"))
print(b("deXYZ" in t), b(t.endswith("eXYZ")), b(t.startswith("abcdeabcde")), b(s.endswith("XYZ")))
r = s.replace("cd", "")
r2 = s.replace("e", "<e>")
r3 = s
print(len(r), len(r2), len(r3), r[:6], r2[999990:1000010], b(r3 == s))
u = s[999990:].upper()
rv = t[::-1]
print(u, rv[:8], len(rv), s[999999], t[1000002])
