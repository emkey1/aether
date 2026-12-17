cnt = [0] * 7
for k in range(200):
    cnt[k % 7] += 1
acc = 0
for i in range(200):
    for j in range(250):
        c = (i * j) % 7
        acc += sum(((c + r) % 7) * cnt[r] for r in range(7))
steps = 100 * 1000 * 20
down = sum(i % 3 for i in range(1000000, 0, -1))
skipped = 0
broke = 0
for i in range(1000):
    lim = 1500 + i % 400
    for k in range(2000):
        if k % 3 == 0:
            continue
        if k > lim:
            broke += 1
            break
        skipped += 1
print(acc, steps, down, skipped, broke)
