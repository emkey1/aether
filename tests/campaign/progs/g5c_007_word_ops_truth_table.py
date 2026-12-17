def t(v):
    return "true" if v else "false"
for a in (False, True):
    for b in (False, True):
        for c in (False, True):
            e1 = a or (b and c)
            e2 = ((not a) and b) or c
            e3 = (a ^ b) and c
            e4 = a and (b ^ c)
            e5 = (not a) ^ b
            e6 = a or ((not b) and (not c))
            e7 = (not (a or b)) == ((not a) and (not b))
            e8 = (a ^ b) ^ c
            e9 = a or (b and not c)
            e10 = (a and b) or (c and not a)
            print(t(a), t(b), t(c) + ":", t(e1) + t(e1), t(e2) + t(e2), t(e3) + t(e3), t(e4) + t(e4), t(e5) + t(e5))
            print(" ", t(e6) + t(e6), t(e7) + t(e7), t(e8) + t(e8), t(e9) + t(e9), t(e10) + t(e10))
