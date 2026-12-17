def isd(c): return c in "0123456789"
def encode(s):
    parts = []; i = 0
    while i < len(s):
        j = i
        while j < len(s) and s[j] == s[i]: j += 1
        c = s[i]
        if isd(c) or c == "\\": c = "\\" + c
        parts.append(str(j - i) + c); i = j
    return "".join(parts)
def decode(code):
    out = []; i = 0
    while i < len(code):
        j = i
        while j < len(code) and isd(code[j]): j += 1
        if j == i: return "", "no count at %d" % i
        n = int(code[i:j])
        if n >= 2**63: return "", "bad count at %d" % i
        if n == 0: return "", "zero count at %d" % i
        if j >= len(code): return "", "missing char at %d" % j
        c = code[j]
        if c == "\\":
            if j + 1 >= len(code): return "", "dangling escape at %d" % j
            c = code[j + 1]; j += 1
        out.append(c * n); i = j + 1
    return "".join(out), ""
samples = ["", "a", "aaab", "abc", "x" * 12 + "y" + "z" * 100, "1112223", "a\\\\b", "\\", "99 bottles",
           "\t\t  \t", "ééé日日本", "aAaA", "0"]
ok = 0
for s in samples:
    code = encode(s); back, err = decode(code)
    same = err == "" and back == s
    if same: ok += 1
    print("[%s] len %d -> [%s] %d%s" % (s.replace("\t", "<t>"), len(s), code.replace("\t", "<t>"), len(code), " ok" if same else " MISMATCH " + err))
print("round trips %d/%d" % (ok, len(samples)))
for code in ["3", "a", "0a", "2\\", "12", "3a0b", "99999999999999999999x", "2\\x1y", "-1a"]:
    text, err = decode(code)
    print("decode [%s] = [%s]" % (code, text) if err == "" else "decode [%s] error: %s" % (code, err))
