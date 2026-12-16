import json
o = json.loads('{"users": [{"name": "ana", "roles": ["admin", "dev"]}, {"name": "bob"}, {"name": "cy", "roles": ["dev"]}, {"name": "dee", "roles": []}, {"name": "eve", "roles": ["ops", "dev", "audit"]}]}')
by = {}
none = []
for u in o["users"]:
    rs = u.get("roles", [])
    if not rs: none.append(u["name"])
    for r in rs:
        by.setdefault(r, []).append(u["name"])
for r in sorted(by):
    print("%s: %s" % (r, ", ".join(by[r])))
print("no roles: " + ", ".join(none))
