def rl(s, out):
    st = {"ch": None, "n": 0, "runs": 0}
    def emit():
        if st["n"] > 0:
            out.append(f"{st['n']}{st['ch']}"); st["runs"] += 1
    for c in s:
        if c != st["ch"]:
            emit(); st["ch"] = c; st["n"] = 1
        else: st["n"] += 1
    emit()
    return st["runs"]
for s in ["aaabccdddd", "xyz", "m" * 12]:
    o = []
    r = rl(s, o)
    print(f"{s} => {''.join(o)} [{r} runs]")
