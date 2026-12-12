m = {3310: "tea", 120: "bagel", 875: "juice", 42: "apple", 2001: "soup", 960: "bread"}
for k in sorted(m.keys()):
    print(f"{k} {m[k]}")
print("names: " + ", ".join(sorted(m.values())))
first = sorted(m.values())[0]
code = [k for k in m if m[k] == first][0]
print(f"first code: {code}")
print(f"codes above 900: {sum(1 for k in m if k > 900)}")
