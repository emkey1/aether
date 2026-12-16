def minMax(xs): return (min(xs), max(xs))
def report(label, xs):
    print(f"{label}: {minMax(xs)[0]}..{minMax(xs)[1]} spread={minMax(xs)[1]-minMax(xs)[0]}")
mon = [12, 7, 19, 3, 15]; tue = [-4, -9, 2, 0]; wed = [8]
report("mon", mon); report("tue", tue); report("wed", wed)
a = mon + tue + wed
print(f"overall: {min(a)}..{max(a)}")
