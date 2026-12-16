def b(x): return "true" if x else "false"
a = "ABC|éé|ABC|éét|\U0001F600\U0001F600|AAé\U0001F600\U0001F600"
bb = "\U0001F600|\\u00|\\u{}|\\u{name}|\\u{41|\\q\\a\\b|\\u00e9|\\\"|\\x41"
c = 'single "dq" ok' + " + " + "double 'sq' ok" + "x"
d = "abcdef"
print(a, len(a))
print(bb, len(bb))
print(c, len(c))
print(d, len(d), b(True), b(True), b(True), b(True))
print(1, 1, b(True), 0x1F600, 255)
