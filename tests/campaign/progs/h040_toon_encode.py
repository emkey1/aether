import json
def enc(v): return json.dumps(v, separators=(",", ":"), ensure_ascii=False)
it = {"name": "é\t\"q\"\\ \u0001 \U0001F600", "count": -3, "ok": True, "ratio": 0.1, "tags": ["a", ""],
      "nums": [[1], []], "tag": {"k": "z", "w": 2.0}, "list": [{"k": "m", "w": 1e20}]}
print(enc(it))
print(enc({"b": 2, "a": 1}), enc([1.0, 0.5, -0.0]), enc(42), enc("x\ny"), enc(False), enc(2.5))
print(enc("a\"b\\c\nd\te\r\u0007é")[1:-1])
