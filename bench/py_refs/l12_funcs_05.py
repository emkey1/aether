animals = ["ant", "bee", "cat", "dog", "eel"]
def swapAt(a, i, j):
    a[i], a[j] = a[j], a[i]
for i, j in [(0, 4), (1, 3), (2, 2), (0, 1), (4, 0)]:
    swapAt(animals, i, j)
    print(f"swap {i} {j}: " + " ".join(animals))
