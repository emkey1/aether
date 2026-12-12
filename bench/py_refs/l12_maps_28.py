none = []
queue = [4, 9, 2, 7]
total = 0
while queue != none:
    v = queue[0]
    queue = queue[1:]
    total += v
    print(f"took {v} total={total}")
xs = [5, 6, 7]
b = xs[3:]
c = [0] * 0
def above(xs, limit):
    return [x for x in xs if x > limit]
d = above(xs, 10)
t = lambda x: "true" if x else "false"
print(f"queue==none: {t(queue == none)}")
print(f"b==none: {t(b == none)}")
print(f"c==none: {t(c == none)}")
print(f"d==none: {t(d == none)}")
print(f"queue==b: {t(queue == b)}")
