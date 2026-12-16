import json
def esc(s):
    return s.replace('\\', '\\\\').replace('"', '\\"').replace('\n', '\\n').replace('\t', '\\t')
labels = ["plain", 'with "quotes"', "back\\slash", "two\nlines", "tab\there"]
vals = [10, 20, 30, 40, 50]
s = '{' + ','.join('"%s":%d' % (esc(l), v) for l, v in zip(labels, vals)) + '}'
print(s)
obj = json.loads(s)
keys = list(obj.keys())
for i, k in enumerate(keys):
    print("key %d: %d chars, value %d" % (i, len(k), obj[k]))
print("keys match: %s" % ('true' if keys == labels else 'false'))
print("total: %d" % sum(obj.values()))
