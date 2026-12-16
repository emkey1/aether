import json
msgs = ['say "hi"', 'C:\\tmp\\new', 'two\nlines', 'tab\tsep', 'plain']
s = '[' + ','.join(json.dumps(m) for m in msgs) + ']'
print(s)
print("json chars=%d" % len(s))
back = json.loads(s)
for i, t in enumerate(back):
    print("%d: len=%d same=%s" % (i, len(t), 'true' if t == msgs[i] else 'false'))
