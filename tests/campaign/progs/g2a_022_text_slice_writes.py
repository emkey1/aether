def sw(X, a, b, E):
    return X[:a] + E + X[b:]
t = sw("hello", 0, 1, "J")
u = sw("héllo", 1, 2, "é")
v = sw("abc", 3, 3, "!")
w = sw("abc", 0, 0, "\U0001F600")
x = sw("abcdef", 2, 4, "")
y = sw("hello", 3, 99, "X")
z = sw("hello", 3, 1, "X")
e = sw("", 0, 0, "new")
n1 = sw("bob", 0, 2, "Zo")
pn = sw("émile", 1, len("émile"), "MILE")
q = "ab\U0001F600"
q = sw(q, 0, 1, "")
print(t, u, len(u), v, w, x, y, z, e)
print("ann", n1, pn, q, len(q))
