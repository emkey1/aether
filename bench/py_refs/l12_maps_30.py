prices = [4.0, 10.0, 2.5, 7.0]
for p in prices:
    print(repr(p))
for i in range(len(prices)):
    prices[i] = prices[i] / 2
print("halved: " + " ".join(repr(p) for p in prices))
t = 0.0
for p in prices:
    t += p
print(f"total={t!r}")
