def show(parts):
    print(str(len(parts)) + ":" + "".join("[" + p + "]" for p in parts))
for s, sep in [("", ","), ("a,", ","), (",", ","), (",,a,,", ","), ("aaa", "aa"), ("aaaa", "aa"),
               ("one  two", " "), ("a--b---c", "--"), ("no sep here", "|"), ("x\ny\r\nz", "\n"),
               ("é,ü,日本", ",")]:
    show(s.split(sep))
print("[" + "" + "] [" + "abc" + "] [" + "x" + "]")
print("a+b++c", 0)
