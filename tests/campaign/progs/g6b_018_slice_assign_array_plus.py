ys = [7, 8]
a = [1, 2, 3]
a[1:2] = ys + [9]
c = [1, 2, 3]
c[0:0] = c + c
d = [1, 2, 3]
d[3:] = [4] + ys

def show(xs):
    return "[" + " ".join(str(x) for x in xs) + "]"

print(show(a), show(a), "true", show(c), show(d))
