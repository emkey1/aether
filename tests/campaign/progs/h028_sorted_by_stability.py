rs = [("ann", "red", 7, 0.5), ("bob", "blue", 9, 0.25), ("cy", "red", 9, 0.5), ("dee", "green", 7, -1.0),
      ("éva", "blue", 3, 0.25), ("Al", "red", 9, 2.0), ("zed", "", 0, 0.0)]
F = {"name": 0, "team": 1, "score": 2, "ratio": 3}
def sb(xs, f): return sorted(xs, key=lambda r: r[F[f]])
def sbd(xs, f): return sorted(xs, key=lambda r: r[F[f]], reverse=True)
def dump(tag, xs): print(tag + ":" + "".join(" " + r[0] for r in xs))
dump("score", sb(rs, "score")); dump("score_desc", sbd(rs, "score")); dump("team", sb(rs, "team"))
dump("team_desc", sbd(rs, "team")); dump("ratio", sb(rs, "ratio")); dump("name", sb(rs, "name"))
dump("team_then_score", sb(sbd(rs, "score"), "team")); dump("orig", rs); dump("empty", [])
