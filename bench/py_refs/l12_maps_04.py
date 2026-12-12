orders = [(3105, 1250), (88, 400), (3105, 799), (512, 2000), (88, 1600), (7, 300), (512, 150), (3105, 101)]
cnt = {}
tot = {}
for c, a in orders:
    cnt[c] = cnt.get(c, 0) + 1
    tot[c] = tot.get(c, 0) + a
for c in cnt:
    print(f"customer {c}: {cnt[c]} orders, total {tot[c]}")
top = None
for c in tot:
    if top is None or tot[c] > tot[top] or (tot[c] == tot[top] and c < top):
        top = c
print(f"top={top}")
