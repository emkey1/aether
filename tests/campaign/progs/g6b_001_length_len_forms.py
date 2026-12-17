texts = ["", "a", "héllo", "日本語", "tab\there", " ", "\\n", "a\nb"]
print("".join(str(len(t)) + " " for t in texts))
print(0, 1, 1000, 990, 1)
grid = [[1, 2, 3], [], [4]]
print(len(grid), len(grid), len(grid), len(grid[0]), len(grid[1]), len(grid[2]), len(grid[0]))
print(3, 3, 0, 0, 3, 3)
items = [5, 6, 7, 8]
print(len(items), len(items), len(items), len(items), 3, 3, items[-1], sum(items))
mi = {}
for k in range(-2, 3):
    mi[k * k] = str(k)
print(2, 2, len(mi), len(mi))
