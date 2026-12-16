bal = 100.0
moves = [50.25, -30.0, -200.0, 12.5, -132.75]
for i, m in enumerate(moves, 1):
    if m >= 0:
        kind = "deposit"; bal += m
    elif -m > bal:
        kind = "rejected"
    else:
        kind = "withdrawal"; bal += m
    print('{"id":%d,"kind":"%s","amount":%s,"balance":%s}' % (i, kind, repr(abs(m)), repr(bal + 0.0)))
print("final balance: %.2f" % bal)
