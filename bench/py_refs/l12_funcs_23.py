x = [0, 4, 4, 0, 2, 6]; y = [0, 0, 3, 3, 5, 1]
def length(t):
    s = 0
    for i in range(len(t)):
        a, b = t[i], t[(i + 1) % len(t)]
        s += abs(x[a] - x[b]) + abs(y[a] - y[b])
    return s
t = [0, 2, 1, 3, 4, 5]
print(f"start: {length(t)}")
for i, j in [(1, 3), (3, 6), (2, 5)]:
    t[i:j] = t[i:j][::-1]
    print(f"reverse {i}..{j}: {' '.join(map(str, t))} length={length(t)}")
