import json
def enc(v):
    if isinstance(v, bool): return 'true' if v else 'false'
    if isinstance(v, int): return str(v)
    if isinstance(v, float): return repr(v)
    if isinstance(v, str): return json.dumps(v, ensure_ascii=False)
    if isinstance(v, list): return '[' + ','.join(enc(x) for x in v) + ']'
    if isinstance(v, dict): return '{' + ','.join(json.dumps(k, ensure_ascii=False) + ':' + enc(x) for k, x in v.items()) + '}'
items = [
    {"sku": "A-100", "qty": 4, "price": 2.5, "active": True},
    {"sku": "B-7", "qty": 0, "price": 10.0, "active": False},
    {"sku": "C-33", "qty": 12, "price": 0.75, "active": True},
]
for it in items:
    print(enc(it))
s = enc(items)
print("all=" + s)
print("chars=%d" % len(s))
