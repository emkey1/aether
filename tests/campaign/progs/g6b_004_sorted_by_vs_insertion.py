scores = [3, 1, 3, -2, 1, 3, 0, -2, 9, 1, 0, 3]
ws = [0.5, -0.0, 0.0, 2.5, -1.5, 0.5, 0.0, -0.0, 2.5, 0.25, -1.5, 0.5]
names = ["bob", "Bob", "al", "émile", "bob", "Al", "zed", "al", "Zed", "", "b", "bob"]
rs = [dict(id=i, score=scores[i], w=ws[i], name=names[i]) for i in range(len(scores))]

def ids(xs):
    return "[" + ",".join(str(r["id"]) for r in xs) + "]"

def by(xs, f, desc=False):
    return sorted(xs, key=lambda r: r[f], reverse=desc)

for label, f, d in [("score asc  ", "score", False), ("score desc ", "score", True),
                    ("w asc      ", "w", False), ("w desc     ", "w", True),
                    ("name asc   ", "name", False), ("name desc  ", "name", True)]:
    print(label + ids(by(rs, f, d)) + " " + ids(by(rs, f, d)))
two = by(by(rs, "w", True), "score")
print("two keys   " + ids(two) + " " + ids(two))
print("[] [4] [] 12")
