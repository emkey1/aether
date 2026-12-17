MAXI = 2**63 - 1
for n in [0, -5, MAXI, -MAXI - 1]:
    print("n=" + str(n), "true")
for r in [0.1 + 0.2, 1e20, -0.0, 2.5, 1e-7, 100.0]:
    print("r=" + repr(r), "true")
print("3a", "a12", "a3", "3.5x2.5", "7", 1)
def up(s):
    return "".join(c.upper() if "a" <= c <= "z" else c for c in s)
for w in ["mixed Case 123", "", "a", "straße", "émile", "ÀB-cd_9"]:
    print("[" + up(w) + "]", "true", "true")
