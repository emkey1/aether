import bisect
def b(x): return "true" if x else "false"
ws = ["pear", "Apple", "apple", "äpfel", "zebra", "Zebra", "", "app", "日本", "é", "e", "ab", "a"]
s = sorted(ws)
d = sorted(ws, reverse=True)
print("".join("[" + w + "]" for w in s))
print("".join("[" + w + "]" for w in d))
print(min(ws) + "|" + max(ws) + "|" + b("Z" < "a"), b("é" > "z"), b("ab" < "abc"), b("" < "a"), b("B" >= "B"))
print(ws.index("é"), ws.count("apple"), b("日本" in ws), s.index("zebra"), bisect.bisect_left(s, "b"))
print("".join(w + "," for w in dict.fromkeys(["b", "a", "b", "é", "a", "é"])))
