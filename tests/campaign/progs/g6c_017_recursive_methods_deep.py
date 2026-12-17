xs = [(i * 7919) % 10007 - 5000 for i in range(100000)]
s = sum(xs)
print(s, s * 1000000 + max(-5000, max(xs)))
head = xs[:60000]
print(sum(head), max(-5000, max(head)), "true")
n = sum(1 for x in xs if x < 0)
print(n, n)
