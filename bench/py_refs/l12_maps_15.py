xs = [8, 3, 7, 14, 5, 7, 6, 11, 2, 9]
less = [x for x in xs if x < 7]
eq = [x for x in xs if x == 7]
gr = [x for x in xs if x > 7]
print("less: " + " ".join(map(str, less)))
print("equal: " + " ".join(map(str, eq)))
print("greater: " + " ".join(map(str, gr)))
print("joined: " + " ".join(map(str, less + eq + gr)))
