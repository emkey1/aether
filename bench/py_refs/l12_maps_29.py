whs = [("A", [5, 3, 8]), ("B", [2, 9, 4, 1]), ("C", [10, 7, 2]), ("D", [])]
rem = {}
for name, ps in whs:
    ps = list(ps)
    cnt = 0
    w = 0
    while w < 16 and ps:
        w += ps[0]
        ps = ps[1:]
        cnt += 1
    rem[name] = ps
    left = " ".join(map(str, ps)) if ps else "none"
    print(f"{name} shipped {cnt} parcels, {w} kg, left: {left}")
for o in ["B", "C", "D"]:
    print(f"A and {o}: " + ("same" if rem["A"] == rem[o] else "different"))
