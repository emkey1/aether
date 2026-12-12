def esc(s):
    return s.replace('\\', '\\\\').replace('"', '\\"').replace('\n', '\\n').replace('\t', '\\t')
m = [("path", "C:\\data\\in.txt"), ("title", 'The "Best" Report'), ("footer", "page 1\npage 2"), ("sep", "\t"), ("empty", "")]
print("{")
for i, (k, v) in enumerate(m):
    print('  "%s": "%s"%s' % (esc(k), esc(v), "," if i < len(m) - 1 else ""))
print("}")
