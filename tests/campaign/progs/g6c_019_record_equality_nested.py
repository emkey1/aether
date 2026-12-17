class Pt:
    def __init__(s, x, y): s.x, s.y = x, y
    def __eq__(s, o): return s.x == o.x and s.y == o.y
class Seg:
    def __init__(s, a, b, tags=None): s.a, s.b, s.tags = a, b, list(tags or [])
    def __eq__(s, o): return s.a == o.a and s.b == o.b and s.tags == o.tags
class Shape:
    def __init__(s, name): s.name, s.segs, s.meta = name, [], {}
    def __eq__(s, o): return s.name == o.name and s.segs == o.segs and s.meta == o.meta
    def ends(s):
        if not s.segs: return (0, 0)
        return (s.segs[0].a.x, s.segs[-1].b.y)
def seg(x1, y1, x2, y2): return Seg(Pt(x1, y1), Pt(x2, y2))
def build(name, z):
    s = Shape(name)
    s.segs = s.segs + [seg(0, 0, 3, 4)]
    s.segs = s.segs + [seg(3, 4, -1, 7)]
    s.segs[1].tags = ["last", "diag"]
    s.meta["len"] = 5.0; s.meta["z"] = z
    return s
b = lambda v: "true" if v else "false"
s1 = build("tri", 0.0); s2 = build("tri", -0.0); s3 = build("Tri", 0.0)
e1 = Shape("e"); e2 = Shape("e")
t1, t2, t3 = s1.ends(), s2.ends(), e1.ends()
print(b(s1 == s2), b(s1 != s2), b(s1 is s2), b(s1 == s3), b(e1 == e2), b(e1 == s1))
print(b(t1 == t2), b(t1 != t3), t1[0], t1[1], b(s1.segs == s2.segs), b(s1.segs[0] == s2.segs[0]), b(s1.segs[0] == s2.segs[1]))
s2.segs[1].b.y = 8
after_deep = s1 == s2
t4 = s2.ends()
s2.segs[1].b.y = 7
restored = s1 == s2
s2.segs[1].tags = s2.segs[1].tags + ["x"]
tags_differ = s1 == s2
s2.segs[1].tags = s2.segs[1].tags[:2]
s2.meta["extra"] = 1.0
meta_differ = s1 == s2
del s2.meta["extra"]
meta_back = s1 == s2
shared = list(s1.segs)
shared[0].a.x = 9
via_shared = s1 == s2
fresh = []
for sg in s2.segs:
    fresh.append(Seg(Pt(sg.a.x, sg.a.y), Pt(sg.b.x, sg.b.y), sg.tags))
s1.segs = [f for f in fresh]   # the field holds its own copy of the array
rebuilt = s1 == s2
not_same = s1.segs[0] is s2.segs[0]
fresh[0].a.y = 5               # fresh's records are shared with s1.segs
fresh_arr_copy = s1 == s2
print(b(after_deep), t4[1], b(restored), b(tags_differ), b(meta_differ), b(meta_back))
print(b(via_shared), s1.segs[0].a.x, b(rebuilt), b(not_same), b(fresh_arr_copy), s1.segs[0].a.y)
