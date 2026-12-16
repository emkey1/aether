words = ["cafe", "naive", "facade", "jalapeno", "uber"]
fixes = [(0, 3, "é"), (1, 2, "ï"), (2, 2, "ç"), (3, 6, "ñ"), (4, 0, "ü"), (0, 0, "C")]
for w, p, c in fixes:
    s = words[w]
    words[w] = s[:p] + c + s[p + 1:]
for w in words:
    print(f"{w} len={len(w)} rev={w[::-1]} third={w[2]}")
print(" ".join(words))
