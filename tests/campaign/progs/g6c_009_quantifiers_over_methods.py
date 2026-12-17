class Task:
    def __init__(s, name, est, done): s.name, s.est, s.done, s.probes = name, est, done, 0
    def ok(s):
        s.probes += 1
        return s.done or s.est <= 3
    def cost(s, r): return s.est * r
    def tag(s): return s.name.lower() + str(s.est)
    def blocked_by(s, deps): return any(not d.done for d in deps)
b = lambda v: "true" if v else "false"
ts = [Task("Plan", 2, False), Task("Build", 8, True), Task("Test", 5, False), Task("Ship", 1, False)]
all_ok = all(t.ok() for t in ts)
p1 = sum(t.probes for t in ts)
any_not = any(not t.ok() for t in ts)
p2 = sum(t.probes for t in ts)
dear = any(ts[i].cost(3) > 20 for i in range(len(ts)))
cheap = all(ts[i].cost(1) < 6 for i in range(0, len(ts), 2))
tags = all(any(c.isdigit() for c in t.tag()) for t in ts)
tlow = all(not c.isupper() for c in ts[1].tag())
mixed = (all(t.est > 0 for t in ts) and not any(t.cost(2) == 16 for t in ts)) or len(ts) == 4
rng = any(k * k == 49 for k in range(10, 0, -1))
print(b(all_ok), p1, b(any_not), p2)
print(b(dear), b(cheap), b(tags), b(tlow))
print("true", "false", b(mixed), b(rng))
print(b(ts[0].blocked_by([])), b(ts[0].blocked_by(ts)), b(ts[0].blocked_by([ts[1]])))
if any(t.name == "Test" and t.est == 5 for t in ts): print("found Test")
if not all(t.done for t in ts): print("not all done")
