import json
def chain(n):
    node = None
    for i in reversed(range(n)):
        node = {"v": i, "kids": [node] if node is not None else []}
    return node
def enc(v):
    return json.dumps(v, separators=(",", ":"))
print(enc(chain(3)))
deep = enc(chain(30))
print(30, 29, len(deep))
