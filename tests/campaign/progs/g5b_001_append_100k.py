xs = []
seed = 20261216
for i in range(100000):
    seed = (seed * 1103515245 + 12345) % 2147483648
    xs.append(seed % 2000001 - 1000000)
xs += [9223372036854775807, -9223372036854775807]
n = len(xs)
core = xs[:100000]
h = 0
for x in core:
    h = (h * 31 + x + 1000000) % 1000000007
print(n, sum(core), min(core), max(core))
print(xs[0], xs[99999], xs[n - 1], min(xs), max(xs))
idx = xs.index(1000001) if 1000001 in xs else -1
print(xs.count(xs[500]), xs.index(xs[77777]), idx, h)
print("".join(str(t) + ";" for t in xs[n - 4:]))
