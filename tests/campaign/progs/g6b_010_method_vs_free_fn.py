steps = [1, -3, 0, 7, (2**63 - 1) // 8]
h = 0
for s in steps:
    h += 2 * s
print(h, h, h, h, "true", "true", "true", "m" * 5, "false")
print(" ".join(f"{4 * 2 * i}:mmmm" for i in range(3)) + " ")
print(20, 20, "true", 12, 12, 12)
