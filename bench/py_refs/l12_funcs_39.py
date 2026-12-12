prices = [20, 35, 12, 50, 8]
charged = []
for p in prices:
    charged.append(float(p) if p <= 15 else p * 0.75)
for i, c in enumerate(charged, 1):
    print(f"item {i}: {repr(c)}")
paid = 0.0
for c in charged:
    paid += c
saved = sum(prices) - paid
print(f"paid {repr(paid)} saved {saved:.2f}")
