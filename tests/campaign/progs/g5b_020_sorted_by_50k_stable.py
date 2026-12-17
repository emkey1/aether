teams = ["red", "blue", "Green", "éclair", "", "blue2"]
rows = []
seed = 31337
for i in range(50000):
    seed = (seed * 1103515245 + 12345) % 2147483648
    t = teams[seed % 6]
    seed = (seed * 1103515245 + 12345) % 2147483648
    rows.append({"id": i, "team": t, "score": seed % 50 - 25, "ratio": (seed % 8) / 4.0})
by_score = sorted(rows, key=lambda r: r["score"])
by_score_desc = sorted(rows, key=lambda r: r["score"], reverse=True)
two = sorted(sorted(rows, key=lambda r: r["score"], reverse=True), key=lambda r: r["team"])
by_ratio = sorted(rows, key=lambda r: r["ratio"], reverse=True)
h = 0
for i in range(0, 50000, 13):
    h = (h * 1000003 + two[i]["id"] + by_score[i]["id"] * 3 + by_score_desc[i]["id"] * 7 + by_ratio[i]["id"] * 11) % 998244353
first_id = by_score[0]["id"]
print(by_score[0]["id"], by_score[49999]["id"], by_score_desc[0]["id"], by_score_desc[49999]["id"], "true")
print("%s/%d/%d %s/%d/%d" % (two[0]["team"], two[0]["score"], two[0]["id"], two[49999]["team"], two[49999]["score"], two[49999]["id"]))
print(repr(by_ratio[0]["ratio"]), by_ratio[0]["id"], repr(by_ratio[49999]["ratio"]), by_ratio[49999]["id"], h)
print(0, "changed", "true")
