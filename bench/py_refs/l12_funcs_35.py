READ, WRITE, EXEC = 4, 2, 1
files = [("notes.txt", 6), ("run.sh", 7), ("secret.key", 4), ("public", 5), ("empty", 0)]
nw = 0
for name, m in files:
    s = ("r" if m & READ else "-") + ("w" if m & WRITE else "-") + ("x" if m & EXEC else "-")
    if not (m & WRITE): nw += 1
    print(f"{name} {s}")
print(f"not writable: {nw}")
