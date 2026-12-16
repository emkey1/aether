names = ["Ann", "Bo", "Cy"]
bal = [0.0, 0.0, 0.0]
for payer, amt in [("Ann", 30), ("Bo", 12.5), ("Cy", 7.25), ("Ann", 4.75)]:
    i = names.index(payer)
    bal[i] += amt
    for k in range(3):
        bal[k] -= amt / 3
for n, b in zip(names, bal):
    print(f"{n}: {b:.2f}")
best = 0
for k in range(3):
    if bal[k] > bal[best]:
        best = k
print(f"largest creditor: {names[best]}")
