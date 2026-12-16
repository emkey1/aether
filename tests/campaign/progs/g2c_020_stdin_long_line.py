import sys
data = sys.stdin.read()
lines = data.split("\n")
a, b, c, d, e = lines[:5]
print(len(a), a[-1], a[0:3], "[" + b + "] [" + c + "]", len(c), "[" + d + "]", int(e) + 1)
rest = "".join(l + "\n" for l in lines[5:-1])
parts = rest.split("\n")
print(len(rest), len(parts), "[" + parts[-1] + "]", "|".join(parts))
print("[] [] []")
