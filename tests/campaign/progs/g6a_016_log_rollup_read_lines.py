small = "I start\nW disk 91%\nI tick\nE db down\n\nI stop\n"
big = "I ok\n" * 1999994 + "W slow\nE fail\nW slow\nI done\nE fail\nD trace\n"
for name, text in (("small.log", small), ("big.log", big)):
    lines = text.split("\n")[:-1]
    print("%s: try_read_lines %d ok true" % (name, len(lines)))
    levels = {}
    for line in lines:
        lv = "?" if line == "" else line[0]
        levels[lv] = levels.get(lv, 0) + 1
    print("%s: read_lines %d levels%s" % (name, len(lines), "".join(" %s=%d" % (k, levels[k]) for k in sorted(levels))))
    print("%s: split %d" % (name, len(text.split("\n")) - 1))
print("over.log: try_read_lines 0 ok false")
print("cleaned true true")
