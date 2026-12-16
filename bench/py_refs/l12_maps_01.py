m = {104: "Ana", 7: "Ben", 230: "Chen", 15: "Dee"}
for i in [7, 99, 230, 15, 104, 8]:
    if i in m:
        print(f"{i} -> {m[i]}")
    else:
        print(f"{i} -> unknown")
del m[7]
del m[15]
print(f"remaining={len(m)}")
for k, v in m.items():
    print(f"{k} {v}")
