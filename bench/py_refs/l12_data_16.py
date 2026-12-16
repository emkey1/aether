import json
o = json.loads('{"engineering": [{"name": "Ann", "salary": 120}, {"name": "Raj", "salary": 110}], "sales": [{"name": "Lee", "salary": 70}], "support": [], "research": [{"name": "Mo", "salary": 95}, {"name": "Ivy", "salary": 105}, {"name": "Tom", "salary": 88}]}')
for d, es in o.items():
    top = "-"; best = None
    for e in es:
        if best is None or e["salary"] > best:
            best = e["salary"]; top = e["name"]
    print("%s: %d people, total %d, top %s" % (d, len(es), sum(e["salary"] for e in es), top))
print("departments=%d" % len(o))
