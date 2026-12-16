import json
def enc(v):
    return json.dumps(v, ensure_ascii=False)
ints = [0, -1, 2**63 - 1, -2**63, 1000000]
reals = [0.0, -0.0, 0.1, 1.0 / 3.0, 1e21, 1e-7, 123456789.0, 1e16, 9007199254740993.0, 1.7976931348623157e308,
         2.2250738585072014e-308, 5e-5, 100.0, 1e22, 1.5, -2.5e-10, 0.1 + 0.2, 0.000001]
texts = ["", "\"", "\\", "a\"b\\c", "\n\r\t", "\x01\x1f", "\x7f", "é", "\U0001F600", " ", "/", "</script>",
         "{\"k\":1}", "\\u0041", " lead and trail "]
for v in ints + reals + texts:
    print(enc(v))
print(enc(True), enc(False), enc(True), enc(-2**63), enc(-5), enc(6.0))
