class Line:
    def __init__(self, sep=","): self.parts = []; self.sep = sep; self.rendered = 0
    def add(self, p): self.parts.append(p)
    def render(self):
        self.rendered += 1
        return self.sep.join(self.parts)
    def width(self): return len(self.render())
    def boxed(self, pad):
        body = self.render()
        edge = "+" + "-" * (len(body) + 2 * pad) + "+"
        return edge + "\n|" + " " * pad + body + " " * pad + "|\n" + edge
def cap(w): return w if not w else w[:1].upper() + w[1:]
words = "alpha,,beta,,gamma,STOP,delta".split(",")
ln = Line(" | ")
r = ln.render(); print("[" + r + "] " + str(ln.width()))
for w in words:
    if w == "": print("skip"); continue
    if w == "STOP": print("stop"); break
    ln.add(cap(w))
    r = ln.render(); print(r, ln.width())
print(ln.boxed(1)); print(ln.boxed(0))
digits = Line("")
out = ""
for i in range(20, -1, -3):
    if i % 2 == 0: continue
    digits.add(str(i))
    out += digits.render() + ";"
print(out)
grid = Line("/")
row = 0
while row < 4:
    row += 1
    for c in range(10):
        if c >= row: break
        grid.add(str(row * 10 + c))
    if row == 2: continue
    print("%d: %s" % (row, grid.render()))
k = 0
while True:
    k += 1
    if k > 3: break
    tmp = Line("-")
    for j in range(k): tmp.add("ab" * j)
    r = tmp.render(); w = tmp.width()
    print("k%d=%s w=%d r=%d" % (k, r, w, tmp.rendered))
print(ln.rendered, digits.rendered, grid.rendered)
