sellers = [("Ana", 800), ("Ben", 1000), ("Cy", 2340), ("Dee", 999)]
total = 0.0
for name, s in sellers:
    b = 100.0 if s < 1000 else s * 0.125
    total += b
    print(f"{name}: sales {s} bonus {repr(float(b))}")
print(f"total bonus {repr(float(total))}")
