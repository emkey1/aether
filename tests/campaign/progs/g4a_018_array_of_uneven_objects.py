import json
J = '{"rows": [{"name": "a", "qty": 2, "price": 1.5, "tags": ["x", "y"]}, {"name": "b", "qty": null, "price": 2}, {"name": "c", "qty": "3", "tags": []}, {}, {"name": "e", "qty": -4, "price": 0.25, "tags": ["z"], "extra": {"deep": [1, 2]}}, {"qty": 9223372036854775807, "name": ""}], "meta": {"count": 6}}'
doc = json.loads(J)
rows = doc["rows"]
def is_int(v): return isinstance(v, int) and not isinstance(v, bool)
def num(v): return (is_int(v) or isinstance(v, float)) and not isinstance(v, bool)
def b(x): return "true" if x else "false"
qty_sum = 0
money = 0.0
tags = 0
for r in rows:
    q = r.get("qty") if is_int(r.get("qty")) else 0
    if q < 1000:
        qty_sum += q
    price = float(r["price"]) if num(r.get("price")) else 0.0
    q1 = r["qty"] if is_int(r.get("qty")) else 1
    money = money + price * q1
    tags += len(r["tags"]) if isinstance(r.get("tags"), list) else 0
for i, r in enumerate(rows):
    name = r["name"] if isinstance(r.get("name"), str) else "?"
    deep = r.get("extra", {}).get("deep")
    print(i, "[" + name + "]", ",".join(r.keys()), b("qty" in r), b("qty" in r and r["qty"] is None), -1, len(deep) if isinstance(deep, list) else 0)
print(qty_sum, repr(money), tags, b(doc["meta"]["count"] == len(rows)))
print(b(all(isinstance(r, dict) for r in rows)), b(any(len(r) == 0 for r in rows)), b(all("name" in r for r in rows)), b(any(isinstance(r.get("qty"), str) for r in rows)))
