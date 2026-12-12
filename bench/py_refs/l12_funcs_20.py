def mask(c):
    if len(c) <= 4: return c
    return c[:2] + "*" * (len(c) - 4) + c[-2:]
for c in ["AB12CD34", "XYZ9", "Q7W", "LONGERCODE2026", "HELLO"]:
    print(f"{c} -> {mask(c)}")
