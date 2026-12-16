def esc(s):
    return s.replace('\\', '\\\\').replace('"', '\\"').replace('\n', '\\n').replace('\t', '\\t')
names = ["Ann", 'Bo "the" Builder', "Cat"]
notes = ["likes C:\\games", "line one\nline two", "tab\there"]
for i, (n, t) in enumerate(zip(names, notes), 1):
    print('{"id": %d, "name": "%s", "note": "%s"}' % (i, esc(n), esc(t)))
