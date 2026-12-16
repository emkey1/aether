t = [10, 20, 30, 40, 50, 60, 70]
def show(name):
    print(f"{name} ({len(t)}):" + "".join(f" {x}" for x in t))
t[1:3] = [21, 22, 23, 24]; show("grow")
t[4:8] = [99]; show("shrink")
t[0:2] = [5, 6]; show("same")
lo, hi = 2, 4
t[lo:hi] = []; show("cut")
print(f"sum={sum(t)}")
