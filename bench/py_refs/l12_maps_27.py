growth = [[0] for _ in range(5)]
for i in range(1, 5):
    growth[i] = growth[i - 1] + [i * i]
for i in range(5):
    print(f"row {i}: " + " ".join(map(str, growth[i])))
print(f"total={sum(sum(r) for r in growth)}")
