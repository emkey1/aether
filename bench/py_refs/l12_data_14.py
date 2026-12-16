import json
src = '{"id": 7, "name": "probe", "ratio": 0.25, "live": true, "parent": null, "tags": ["a", "b"], "pos": {"x": 1, "y": 2}, "meta": {"rev": 3, "extra": {}, "by": "ops"}}'
d = json.loads(src)
def kind(v):
    if v is None: return "null"
    if isinstance(v, bool): return "bool"
    if isinstance(v, int): return "int"
    if isinstance(v, float): return "real"
    if isinstance(v, str): return "text"
    if isinstance(v, list): return "array"
    if isinstance(v, dict): return "object"
for k, v in d.items():
    print(f"{k}: {kind(v)}")
print(f"keys={len(d)}")
for k, v in d.items():
    if isinstance(v, dict):
        print(f"object {k} -> {','.join(v.keys())}")
