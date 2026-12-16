pairs = [(5, 3), (0, 2), (7, 1), (5, 4), (2, 0), (9, 2)]
dec = []
for v, c in pairs:
    dec += [v] * c
print("decoded: " + " ".join(map(str, dec)))
print(f"length={len(dec)}")
enc = []
for v in dec:
    if enc and enc[-1][0] == v:
        enc[-1][1] += 1
    else:
        enc.append([v, 1])
print("encoded: " + " ".join(f"{v}x{c}" for v, c in enc))
