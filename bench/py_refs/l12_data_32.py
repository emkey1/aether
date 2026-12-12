import unicodedata
s = unicodedata.normalize("NFC", "José;Zoë;Ångström;Søren;Dvořák")
parts = s.split(";")
for i in range(len(parts)):
    p = parts[i]
    print(f"{i}: {p} len={len(p)} first={p[0]} last={p[-1]} mid={p[1:3]}")
longest = parts[0]
for p in parts[1:]:
    if len(p) > len(longest):
        longest = p
print(f"longest: {longest}")
print(f"total characters: {sum(len(p) for p in parts)}")
