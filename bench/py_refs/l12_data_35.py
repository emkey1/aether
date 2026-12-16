import unicodedata
names = [unicodedata.normalize("NFC", n) for n in ["José", "Zoë", "Ångström", "Søren Kierkegaard", "Dvořák"]]
scores = [91.5, 78.25, 88.0, 69.75, 95.4]
print("[" + f"{'name':>10}" + "]" + f"{'score':>8}")
for n, s in zip(names, scores):
    print("[" + f"{n:>10}" + "]" + f"{s:8.2f}")
print("[" + f"{'é':>3}" + "] [" + f"{'ab':>1}" + "]")
