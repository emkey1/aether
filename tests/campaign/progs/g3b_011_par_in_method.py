# Twin: a method runs a par block over two field records (self.left,
# self.right) and a par loop over a local copy of an array field; the copy
# shares the records, so the writes land in self.rows (manual 1055).
tri = lambda n: n * (n - 1) // 2
s = sum(tri(i * 3) for i in range(12))
print(tri(100), tri(200), s, tri(33), 0, 0)
