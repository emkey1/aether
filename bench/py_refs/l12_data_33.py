import unicodedata
s = unicodedata.normalize("NFC", "Zürich:421,São Paulo:12325,Kraków:800,Reykjavík:139,Malmö:360,Oslo:709")
rows = []
for e in s.split(","):
    c, n = e.split(":")
    rows.append((c, int(n)))
def row(a, b):
    return f"{a:<12}|{str(b):>7}"
print(row("City", "Pop(k)"))
print("-" * 20)
for c, n in rows:
    print(row(c, n))
print("-" * 20)
print(row("Total", sum(n for _, n in rows)))
