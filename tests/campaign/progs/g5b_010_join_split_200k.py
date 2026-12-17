parts = []
for i in range(200000):
    parts.append("" if i % 7 == 3 else str(i * 37 % 1000))
line = ";;".join(parts)
back = line.split(";;")
one = line.split("#")
semi = line.split(";")
edge = (";;" + line + ";;").split(";;")
empty = "".split(";;")
total = sum(int(p) if p else 0 for p in back)
b = lambda x: "true" if x else "false"
print(len(line), len(back), b(back == parts), total)
print(len(one), len(one[0]), len(semi), len(edge), "[" + edge[0] + "]", "[" + edge[-1] + "]")
print(len(empty), "[" + empty[0] + "]", "[]", line.count(";;"), back[199999], b(back[3] == ""))
