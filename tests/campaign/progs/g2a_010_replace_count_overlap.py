def b(x): return "true" if x else "false"
def rep(s, o, n): return s if o == "" else s.replace(o, n)
def cnt(s, o): return 0 if o == "" else s.count(o)
cases = ["aaaaa", "ababa", "abab", "a\U0001F600b\U0001F600", "café café", "line1\nline2\n", "", "x"]
olds = ["aa", "aba", "ab", "\U0001F600", "é", "\n", "", "xx", "a"]
for s in cases:
    out = ""
    for o in olds:
        out += "{" + rep(s, o, "<" + o + ">") + "|" + str(cnt(s, o)) + "|" + str(s.find(o)) + "}"
    print(out)
print(rep("aaa", "a", "aa"), rep("abc", "abc", "") + "|" + rep("ab", "abc", "Z"), rep(rep("abba", "a", "b"), "b", "a"))
print(cnt("\U0001F600" * 3, "\U0001F600" * 2), cnt("aaa", "aaaa"), "\U0001F600é日x".find("x"), "\U0001F600é日x".find("日x"), "abc".find("abc"))
print(b("" in "abc"), b("" in ""), b("a" in ""), b("́" in "é"), b("e" in "é"))
