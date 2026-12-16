xs = [i * 7919 % 20011 - 10000 for i in range(20000)]
print(len(xs), sum(xs), sum(xs), max(xs), "true", "false", -5)
keys = ["k" + str((i * 37) % 3000) for i in range(3000)]
obj = {}
for i, k in enumerate(keys):
    obj.setdefault(k, i)
print(3000, 3000, keys[0], keys[1], keys[2999], obj["k37"], obj["k2999"])
