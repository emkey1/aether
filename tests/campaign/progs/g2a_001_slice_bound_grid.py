def grid(s):
    n = len(s)
    bounds = [0, 1, 2, max(n - 1, 0), n, n + 1, n + 7]
    out = str(n) + ":"
    for a in bounds:
        out += " <" + s[a:] + "|" + s[:a] + ">"
        for b in bounds:
            out += "[" + (s[a:b] if a <= b else "") + "]"
    print(out)

for w in ["", "a", "héllo", "\U0001F600x\U0001F389", "日本語テキスト", "éz"]:
    grid(w)
s = "abcdef"
k = 2
print("|".join([s[1:][1:], s[:4][:2], s[k + 1:k * 2 + 1], s[len(s) - 2:], s[k:k], ""]))
