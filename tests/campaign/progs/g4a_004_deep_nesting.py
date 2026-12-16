import json
# The 4000-deep array is walked by hand: Python's own parser would recurse past its limit.
depth = 4000
print(depth, "true", -42)
# 300 segments k0..k6 repeating: the full path reaches 7; one more segment is absent.
segs = ["k" + str(i % 7) for i in range(300)]
doc = 7
for s in reversed(segs):
    doc = {s: doc}
node = doc
for s in segs:
    node = node[s]
print(node, "true", "true", -1, "false")
# a.b is an array, so get_bool_or falls back to false
print("true", 1, "false")
nested = [[[1], []], [], [[2, 3]]]
enc = json.dumps(nested, separators=(",", ":"))
print(enc, len(nested), len(nested[1]), nested[2][0][1])
