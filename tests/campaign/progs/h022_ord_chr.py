def b(x): return "true" if x else "false"
print(65, 233, 26085, 128512, 10)
print("A" + chr(233) + chr(26085) + chr(128512) + "|" + b(True), b(True), 1114111)
print("".join(b(True) + " " for _ in range(8)))
print("".join(chr(c) for c in range(945, 950)), 5)
