import json
def enc(v):
    return json.dumps(v, ensure_ascii=False, separators=(",", ":"))
def mk(x):
    return {"x": x, "y": 0.5 * x}
s = {"label": "tab\there \"q\"", "on": True, "origin": mk(0), "pts": [mk(1), mk(-2)],
     "named": {"b": mk(3), "a": mk(4)}, "weight": 2.0, "count": 99}
bare = {"label": "none", "on": True, "origin": mk(9), "pts": [], "named": {}, "weight": 2.0, "count": 0}
print(enc(s))
print(enc(bare))
print(enc(s["pts"][1]), enc(s["origin"]), enc(mk(5)), enc(s["named"]["a"]))
print(enc(bare["named"]), enc(s["pts"]))
print("true" if len(enc([bare, s])) == len(enc(bare)) + len(enc(s)) + 3 else "false")
