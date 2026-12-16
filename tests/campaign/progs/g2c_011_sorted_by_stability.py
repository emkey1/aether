rows = [(1, "b", 0.5, 2), (2, "a", -1.0, 2), (3, "b", 0.5, 1), (4, "", 1e10, 2),
        (5, "a", -1.0, -2**63), (6, "B", 0.5, 2**63 - 1), (7, "é", -0.0, 0), (8, "e", 0.0, 0)]
F = {"id": 0, "name": 1, "w": 2, "k": 3}
def by(rs, f, desc=False):
    return sorted(rs, key=lambda r: r[F[f]], reverse=desc)
def show(tag, rs):
    print(tag + ":" + "".join(" %d" % r[0] for r in rs))
show("name", by(rows, "name"))
show("name_desc", by(rows, "name", True))
show("w", by(rows, "w"))
show("w_desc", by(rows, "w", True))
show("k", by(rows, "k"))
show("k_desc", by(rows, "k", True))
show("name_then_w", by(by(rows, "w", True), "name"))
show("k_then_name", by(by(rows, "name"), "k", True))
show("empty", [])
show("one", [rows[3]])
show("orig", rows)
