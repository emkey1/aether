s = "the quick brown fox jumps over the lazy dog and keeps running far away"
lines = []
line = []
for w in s.split(" "):
    if not line or len(" ".join(line + [w])) <= 16:
        line += [w]
    else:
        lines += [" ".join(line)]
        line = [w]
if line:
    lines += [" ".join(line)]
for i, l in enumerate(lines, 1):
    print(f"{i} [{l}]")
print(f"lines={len(lines)}")
