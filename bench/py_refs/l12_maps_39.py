from bisect import bisect_left
words = sorted(["pear", "peach", "apple", "pea", "plum", "peanut", "apricot", "banana", "pecan"])
for p in ["pea", "ap", "b", "pl", "x", "pe"]:
    i = bisect_left(words, p)
    out = []
    while i < len(words) and words[i].startswith(p):
        out.append(words[i])
        i += 1
    print(f"{p}: " + (" ".join(out) if out else "(none)"))
