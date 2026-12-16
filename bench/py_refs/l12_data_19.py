import json
o = json.loads('{"orders": [{"id": "A1", "items": [{"sku": "p", "qty": 2, "price": 3.5}, {"sku": "q", "qty": 1, "price": 10.0}]}, {"id": "B2"}, {"id": "C3", "items": []}, {"id": "D4", "items": [{"sku": "r", "qty": 4, "price": 1.25}]}]}')
grand = 0.0
none = []
for od in o["orders"]:
    its = od.get("items", [])
    t = 0.0
    for it in its:
        t += it["qty"] * it["price"]
    grand += t
    if not its: none.append(od["id"])
    print("%s: %d items, total %.2f" % (od["id"], len(its), t))
print("orders without items: " + ", ".join(none))
print("grand total %.2f" % grand)
