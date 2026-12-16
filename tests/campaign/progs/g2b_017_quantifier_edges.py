b = lambda v: "true" if v else "false"
xs = [4, -2, 7, 0]
checks = 0
def probe(v):
    global checks
    checks += 1
    return v > 0
def q_all(seq, f):
    for v in seq:
        if not f(v):
            return False
    return True
def q_any(seq, f):
    for v in seq:
        if f(v):
            return True
    return False
allPos = q_all(xs, probe); c1 = checks
anyPos = q_any(xs, probe); c2 = checks
anyEmpty = q_any([], probe); c3 = checks
print(b(allPos), c1, b(anyPos), c2, b(anyEmpty), c3)
e1 = all(False for i in range(5, 5))
e2 = any(True for i in range(5, 0))
e3 = all(False for i in range(0, 5, -1))
down = any(i == 1 for i in range(10, 0, -3))
nested = all(any(i + j == 2 for j in range(3)) for i in range(3))
nested2 = any(all(i * j == 0 for j in range(3)) for i in range(3))
sl = all(v >= 0 for v in xs[2:])
fld = all(v % 2 == 0 for v in [2, 4, 6])
print(*[b(v) for v in (e1, e2, e3, down, nested, nested2, sl, fld)])
notAll = not all(x > -5 for x in xs)
bangAny = not any(x > 100 for x in xs)
withStep = all(i % 3 == 0 for i in range(0, 10, 3))
txt = all(c == "a" for c in "aaa")
txtEmpty = any(True for c in "")
inIf = 1 if any(x == 0 for x in xs) else 2
paren = all(False for x in []) and any(x == 7 for x in xs)
wordOps = any((x < 0 and x > -3) or x == 99 for x in xs)
print(b(notAll), b(bangAny), b(withStep), b(txt), b(txtEmpty), inIf, b(paren), b(wordOps))
big = True
negStep = all(i % 2 == 0 for i in range(6, -1, -2))
cnt = sum(1 for k in range(4) if all(xs[i] != 7 for i in range(k)))
print(b(big), b(negStep), cnt)
