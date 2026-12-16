import json
def enc(v):
    return json.dumps(v, separators=(",", ":"), ensure_ascii=False)
s = {"name": "trié\"", "pts": [{"x": -2**63, "y": 0.1}, {"x": 2**63 - 1, "y": -2.0}],
     "tags": {"b": 2, "a": 1}, "on": True, "grid": [[], [1, -1]], "origin": {"x": 0, "y": 1e-7}}
print(enc(s))
print("name,pts,tags,on,grid,origin", "b,a")
print("true", -2**63, 2**63 - 1, "true", repr(-2.0), "true")
print(2, 0, -1, "true", repr(1e-7), 2)
