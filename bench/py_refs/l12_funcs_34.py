c = [3, 0, 0, 5, 0, 2, 7, 0, 0, 0, 1]
idle = [h for h in range(len(c)) if not c[h]]
best = cur = 0
for v in c:
    if not v:
        cur += 1; best = max(best, cur)
    else: cur = 0
t = sum(c)
print("idle hours: " + ",".join(map(str, idle)))
print(f"longest idle streak: {best}")
print(f"events: {t} quiet day: {'true' if not t else 'false'}")
