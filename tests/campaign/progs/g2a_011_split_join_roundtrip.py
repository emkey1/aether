def b(x): return "true" if x else "false"
texts = ["", ",", ",,", "a,", ",a", ",a,", "a,,b", "abc", "\U0001F600,\U0001F600", "a, b ,c", "ab--cd----ef", "x\U0001F600\U0001F600y", "é,é"]
seps = [",", "--", "\U0001F600", "\U0001F600\U0001F600", ", ", "abc", "longer than any text"]
for s in texts:
    out = str(len(s.split(","))) + ":"
    for sep in seps:
        parts = s.split(sep)
        out += " " + str(len(parts)) + b(sep.join(parts) == s)
    out += " e" + "true" + "true"
    print(out)
print("".join("<" + p + ">" for p in "ab--cd----ef".split("--")))
back = "|".join(["", "x", "", "y", ""]).split("|")
print(len(back), "+".join(back), "\U0001F600,\U0001F600".split(",")[1], len("x\U0001F600\U0001F600y".split("\U0001F600")))
