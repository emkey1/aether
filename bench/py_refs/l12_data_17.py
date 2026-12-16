import json
old = json.loads('{"timeout": 30, "retries": 3, "port": 8080, "verbose": 0, "cache": 64}')
new = json.loads('{"port": 8081, "timeout": 30, "workers": 4, "retries": 5, "cache": 64}')
a = c = r = u = 0
for k, v in new.items():
    if k not in old:
        print("added %s=%d" % (k, v)); a += 1
    elif old[k] != v:
        print("changed %s: %d -> %d" % (k, old[k], v)); c += 1
    else:
        u += 1
for k in old:
    if k not in new:
        print("removed %s" % k); r += 1
print("summary: %d added, %d changed, %d removed, %d unchanged" % (a, c, r, u))
