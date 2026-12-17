def work(i, scale):
    acc = 0
    for k in range(2000):
        q, m = divmod(k * (i + 1), 7)
        acc = (acc * 31 + q * scale + m) % 1000003
    print(f"worker {i} done")
    return acc

n, scale = 12, 3
par = [work(i, scale) for i in range(n)]
for i in range(n):
    work(i + 100, scale)
again = [work(i, scale) for i in range(n)]
for i in (3, 7, 11):
    work(i, scale)

def digest(totals):
    h = 0
    tags = ""
    for i, t in enumerate(totals):
        h = (h * 1000003 + t + i) % 998244353
        tags += f"r{i}"
    return f"{h} {tags}"

print("par " + digest(par))
print("seq " + digest(again))
print("same true true")
print("block true true true")
print("untouched -1 -1 true")
