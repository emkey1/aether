import json, math
def enc(v):
    if isinstance(v, bool): return 'true' if v else 'false'
    if isinstance(v, int): return str(v)
    if isinstance(v, float): return repr(v)
    if isinstance(v, str): return json.dumps(v, ensure_ascii=False)
    if isinstance(v, list): return '[' + ','.join(enc(x) for x in v) + ']'
    if isinstance(v, dict): return '{' + ','.join(json.dumps(k) + ':' + enc(x) for k, x in v.items()) + '}'
def route(name, pts):
    d = 0.0
    for (a, b), (c, e) in zip(pts, pts[1:]):
        d += math.sqrt((c - a) ** 2 + (e - b) ** 2)
    return {"name": name, "stops": [{"x": x, "y": y} for x, y in pts], "dist": round(d, 2)}
print(enc(route("loop", [(0,0),(3,4),(6,0),(0,0)])))
print(enc(route("hop", [(1,1),(2,3)])))
