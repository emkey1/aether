import json
BS = chr(92)
J = '["\\u0041\\u00E9\\u00e9\\u20AC", "\\uD83D\\uDE00", "\\ud83d\\ude00x", "\\/\\b\\f\\"\\\\", "\\uFFFF", "\\uD800\\uDC00", "\\uDBFF\\uDFFF", "\xfc", "\\u00fc", "\\u0001\\u001F\\u007f", "\\uFEFF", "\\u2028\\u2029", "e\\u0301", "\\uD834\\uDD1E", "a\\tb\\nc\\r"]'
K = '{"\\u00e9t\\u00E9": 1, "\\ud83d\\ude00": 2}'
for s in json.loads(J):
    print(len(s), ",".join(str(ord(c)) for c in s))
    e = json.dumps(s, ensure_ascii=False)
    print(e, e[1:-1])
k = json.loads(K)
print("true", k.get("\u00e9t\u00e9", -1), k.get("\u00e9t\u00e9", -1), k.get("\U0001F600", -1), "|".join(k))
