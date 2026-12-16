rs = [("Kip", "KEN", 7520), ("Ana", "ESP", 7710), ("Bo", "SWE", 7700), ("Eli", "KEN", 7480), ("Rui", "ESP", 7600), ("Ola", "SWE", 7905)]
def clock(s):
    return "%d:%02d:%02d" % (s // 3600, (s % 3600) // 60, s % 60)
def pace(s, km):
    p = s // km
    return "%d:%02d" % (p // 60, p % 60)
o = sorted(rs, key=lambda r: r[2])
o = sorted(o, key=lambda r: r[1])
for n, c, s in o:
    print("%s %s %s pace %s/km" % (c, n, clock(s), pace(s, 42)))
f = min(rs, key=lambda r: r[2]); sl = max(rs, key=lambda r: r[2])
print("fastest: %s, slowest: %s" % (f[0], sl[0]))
