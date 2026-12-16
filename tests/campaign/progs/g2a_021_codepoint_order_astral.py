import bisect
def fc(w): return ord(w[0]) if w else -1
def b(x): return "true" if x else "false"
ws = ["�", "\U00010000", "", "\U0001F600", "￿", "z", "\U0010FFFF", "", "߿", "ࠀ", "a\U00010000", "a�", "\U0001F600a", "\U0001F600"]
s = sorted(ws)
d = sorted(ws, reverse=True)
u = list(dict.fromkeys(s))
print("".join(str(len(w)) + ":" + str(fc(w)) + " " for w in s))
print("".join(str(fc(w)) + " " for w in d))
print("".join(str(fc(w)) + " " for w in u))
print(b("" < "\U00010000"), b("�" < "\U0001F600"), b("a�" < "a\U00010000"), b("\U0001F600" > "￿"), b("߿" < "ࠀ"), b("\U0001F600" <= "\U0001F600a"), b("\U0001F600" != "\U0001F600a"))
bs = s.index("\U0001F600") if "\U0001F600" in s else -1
bs2 = s.index("퟿") if "퟿" in s else -1
print(fc(min(ws)), ord(max(ws)), bs, bisect.bisect_left(s, ""), bisect.bisect_left(s, "\U0010FFFF\U0010FFFF"), bs2)
tags = [("�", 1), ("\U0001F600", 2), ("", 3), ("\U0001F600", 4), ("\U00010000", 5)]
bl = sorted(tags, key=lambda t: t[0])
bld = sorted(tags, key=lambda t: t[0], reverse=True)
# stable descending: equal keys keep their input order
bld = []
for key in sorted(set(t[0] for t in tags), reverse=True):
    bld += [t for t in tags if t[0] == key]
print("".join(str(t[1]) for t in bl) + " " + "".join(str(t[1]) for t in bld))
