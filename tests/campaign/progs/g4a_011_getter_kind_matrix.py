import json
J = '{"i": 7, "neg": -3, "r": 2.5, "rw": 3.0, "big": 18446744073709551616, "t": "7", "te": "", "tt": "true", "b": true, "bf": false, "n": null, "a": [1], "o": {"k": 1}}'
INT_MIN, INT_MAX = -2**63, 2**63 - 1
doc = json.loads(J, parse_int=lambda s: ("int", int(s)), parse_float=lambda s: ("real", float(s)))
MISSING = object()

def kind(v):
    if v is None:
        return "null", None
    if isinstance(v, tuple):
        k, x = v
        if k == "int" and INT_MIN <= x <= INT_MAX:
            return "int", x
        return "real", float(x)
    if isinstance(v, bool):
        return "bool", v
    if isinstance(v, str):
        return "text", v
    if isinstance(v, list):
        return "array", v
    return "object", v

def walk(path):
    node = doc
    for seg in path.split("."):
        if isinstance(node, dict) and seg in node:
            node = node[seg]
        else:
            return MISSING
    return node

def b(x):
    return "true" if x else "false"

for p in ["i", "neg", "r", "rw", "big", "t", "te", "tt", "b", "bf", "n", "a", "o", "missing", "o.k", "a.0", "o.k.z", "t.x"]:
    v = walk(p)
    k, x = kind(v) if v is not MISSING else ("missing", None)
    as_int = x if k == "int" else -1
    as_real = float(x) if k in ("int", "real") else -0.5
    as_text = x if k == "text" else "fb"
    bt = x if k == "bool" else True
    bf = x if k == "bool" else False
    print(p, as_int, repr(as_real), "[" + as_text + "]", b(bt), b(bf), b(v is not MISSING))
for p in ["missing", "o.zz", "a.0", "n.x"]:
    print(p, 0, 0.0, "[]", "false")
