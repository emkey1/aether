import json
s = "the cat and the dog and the bird saw a cat"
m = {}
for w in s.split(" "):
    m[w] = m.get(w, 0) + 1
print('{' + ','.join(json.dumps(k) + ':' + str(v) for k, v in m.items()) + '}')
rep = sorted(k for k, v in m.items() if v > 1)
print('[' + ','.join(json.dumps(k) for k in rep) + ']')
print("distinct=%d" % len(m))
