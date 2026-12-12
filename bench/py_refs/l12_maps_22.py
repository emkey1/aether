emps = [("ceo", None), ("cto", "ceo"), ("cfo", "ceo"), ("dev1", "cto"), ("dev2", "cto"), ("intern", "dev1"), ("acct", "cfo")]
chain = {}
for e, m in emps:
    chain[e] = [e] if m is None else chain[m] + [e]
for e, _ in emps:
    print(f"{e}: " + " > ".join(chain[e]))
best = None
for e, _ in emps:
    if best is None or len(chain[e]) > len(chain[best]):
        best = e
print(f"deepest: {best}")
