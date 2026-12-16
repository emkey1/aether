b = "the cat sat on the mat"
edits = [(4, 3, "dog"), (0, 3, "A"), (10, 2, "near"), (19, 3, "rug"), (0, 0, ">> ")]
for k, (s, l, r) in enumerate(edits, 1):
    b = b[:s] + r + b[s + l:]
    print(f"{k}: {b} ({len(b)})")
