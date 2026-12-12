def esc(s):
    return s.replace('\\', '\\\\').replace('"', '\\"').replace('\n', '\\n').replace('\t', '\\t')
rows = ['1|Widget "Pro"|best seller', '2|Cable 2m|ships in 3\tdays', '3|Mug\\Cup|fragile']
print("[")
for i, r in enumerate(rows):
    a, b, c = r.split("|")
    print('  {"id": %d, "product": "%s", "comment": "%s"}%s' % (int(a), esc(b), esc(c), "," if i < len(rows) - 1 else ""))
print("]")
print("rows=%d" % len(rows))
