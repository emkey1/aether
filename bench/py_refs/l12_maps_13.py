acc = {4410: ["Kim", 5000], 1023: ["Lou", 1200], 7788: ["Max", 0], 2001: ["Nia", 3000]}
for f, t, c in [(4410, 7788, 1500), (1023, 2001, 2000), (2001, 1023, 500), (9999, 4410, 100), (7788, 1023, 1500)]:
    if f not in acc or t not in acc:
        print(f"refused {f}->{t}: unknown account")
    elif acc[f][1] < c:
        print(f"refused {f}->{t}: insufficient funds")
    else:
        acc[f][1] -= c
        acc[t][1] += c
        print(f"ok {f}->{t} {c}")
for k in sorted(acc):
    print(f"{k} {acc[k][0]} {acc[k][1]}")
