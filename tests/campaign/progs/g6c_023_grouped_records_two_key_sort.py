class Run:
    def __init__(s, who, lane, secs, place): s.who, s.lane, s.secs, s.place = who, lane, secs, place
def line(rs): return " ".join("%s@%s#%d" % (r.who, repr(r.secs), r.place) for r in rs)
def sb(rs, f): return sorted(rs, key=lambda r: getattr(r, f))
def sbd(rs, f): return sorted(rs, key=lambda r: getattr(r, f), reverse=True)  # stable: ties keep order
raw = ["ann,A,9.5,2", "bob,B,-1.0,1", "Cy,A,9.5,1", "dee,B,0.0,3", "éva,A,3.25,2",
       "zed,B,-0.0,3", "Al,A,9.5,2", "bo,C,7.0,1"]
groups = {}; allr = []
for ln in raw:
    f = ln.split(",")
    r = Run(f[0], f[1], float(f[2]), int(f[3]))
    groups.setdefault(r.lane, [])
    groups[r.lane] = groups[r.lane] + [r]
    allr.append(r)
for k in groups:
    print(k + ": " + line(sb(sbd(groups[k], "secs"), "place")))
print(line(sb(allr, "who")))
print(line(sbd(sb(allr, "who"), "secs")))
print(line(sb(sb(allr, "secs"), "lane")))
groups["A"] = sb(groups["A"], "who")
groups["A"][0].place = 9
first = groups["A"][0]
print(first.who, allr[6].place, line(groups["A"]))
print(len(groups), len(groups["C"]), line(sbd(groups["C"], "place")))
