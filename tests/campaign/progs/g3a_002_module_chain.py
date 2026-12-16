UNIT = 7
def inc(x): return x + UNIT
def run(n):
    total = UNIT * 10
    last = 0
    for i in range(n):
        total += inc(i)
        last = total
    return last + inc(inc(n))
def label(n): return "run(%d)=%d" % (n, run(n))
print(run(0))
print(run(3))
print(label(4))
print(label(0) + ";" + label(1))
