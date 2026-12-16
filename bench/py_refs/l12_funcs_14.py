def tokenize(s, out):
    cur = [""]; longest = [0]
    def flush():
        if cur[0] != "":
            out.append(cur[0]); longest[0] = max(longest[0], len(cur[0])); cur[0] = ""
    for ch in s:
        if ch in " ,;": flush()
        else: cur[0] += ch
    flush()
    return longest[0]
out = []
L = tokenize("red, green;;blue  violet,ochre", out)
print(f"count={len(out)} longest={L}")
for i, w in enumerate(out): print(f"{i}: {w}")
