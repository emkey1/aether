adj = [[1, 4], [0, 2, 3], [1], [1, 5], [0, 5], [3, 4], [7], [6]]
def dfs(adj, start, order):
    seen = [False] * len(adj)
    def visit(v):
        seen[v] = True; order.append(v)
        for w in adj[v]:
            if not seen[w]: visit(w)
    visit(start)
for s in [0, 5, 6]:
    o = []
    dfs(adj, s, o)
    print(f"from {s}: {' -> '.join(map(str, o))} ({len(o)} reached)")
