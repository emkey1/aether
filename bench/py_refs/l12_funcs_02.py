def isort(xs):
    for i in range(1, len(xs)):
        k = xs[i]; j = i - 1
        while j >= 0 and xs[j] > k:
            xs[j + 1] = xs[j]; j -= 1
        xs[j + 1] = k
fruit = ["pear", "apple", "fig", "banana", "cherry", "apple"]
birds = ["wren", "owl", "kite", "heron"]
isort(fruit); isort(birds)
print(", ".join(fruit))
print(", ".join(birds))
print(f"first={fruit[0]} last={birds[-1]}")
