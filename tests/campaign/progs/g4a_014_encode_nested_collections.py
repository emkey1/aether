import json
def enc(v):
    return json.dumps(v, ensure_ascii=False, separators=(",", ":"))
m = {}
m["z"] = 1
m["a"] = 2
m["m"] = 3
m["z"] = 10
del m["a"]
m["a"] = 20
odd = {"": "empty", "q\"uote": "x", "line\nbreak": "y", "back\\slash": "z", "ctl\x01": "w", "\U0001F600": "\t"}
nest = {"one": {"xs": [1, -2, 3], "none": []}, "zero": {}}
grid = [[], ["a", ""], ["\"", "\\"]]
flags = [True, False, True]
rr = [[0.5, -0.0], [], [1e100]]
lm = [{"t": True}, {}]
print(enc(m))
print(enc(list(m.keys())), enc(list(m.values())))
print(enc(odd))
print(enc(nest))
print(enc(grid), enc(flags), enc(rr))
print(enc(lm))
