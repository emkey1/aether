s = [42.0, 77.5, 63.0, 90.0, 55.5]
def rescale(xs):
    h = max(xs)
    for i in range(len(xs)):
        xs[i] = xs[i] * (100 / h)
def floor_(xs, f):
    for i in range(len(xs)):
        if xs[i] < f: xs[i] = f
rescale(s)
print("scaled:" + "".join(f" {x:.1f}" for x in s))
floor_(s, 50.0)
print("clamped:" + "".join(f" {x:.1f}" for x in s))
print(f"mean={sum(s)/len(s):.2f}")
# alt formula check
s2 = [x * 100 / 90.0 for x in [42.0, 77.5, 63.0, 90.0, 55.5]]
