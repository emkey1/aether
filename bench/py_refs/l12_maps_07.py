from collections import deque
edges = [(10, 20), (10, 30), (20, 40), (30, 40), (40, 50), (60, 70), (50, 10)]
adj = {}
for u, v in edges:
    adj.setdefault(u, [])
    adj.setdefault(v, [])
    adj[u].append(v)
    adj[v].append(u)
dist = {10: 0}
order = []
q = deque([10])
while q:
    n = q.popleft()
    order.append(n)
    for w in adj[n]:
        if w not in dist:
            dist[w] = dist[n] + 1
            q.append(w)
print("order: " + " ".join(map(str, order)))
for n in order:
    print(f"{n} dist={dist[n]}")
print("unreached: " + " ".join(str(n) for n in sorted(adj) if n not in dist))
