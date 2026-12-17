import sys, datetime, calendar
NAMES = ["Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"]
def parse(t):
    p = t.split("-")
    if len(p) != 3 or not all(x and all(c in "0123456789" for c in x) for x in p): return None
    try: return datetime.date(int(p[0]), int(p[1]), int(p[2]))
    except ValueError: return None
def fmt(d): return "%04d-%02d-%02d %s" % (d.year, d.month, d.day, NAMES[d.weekday()])
def try_int(t):
    s = t.strip(); b = s[1:] if s[:1] in "+-" else s
    if not b or not all(c in "0123456789" for c in b): return 0, False
    return int(s), True
for line in sys.stdin.read().split("\n"):
    if line == "": continue
    w = line.split(" ")
    d = parse(w[0])
    n, ok = try_int(w[2] if len(w) == 3 else "x")
    if d is None: res = "invalid date"
    elif len(w) == 2 and w[1] == "dow": res = fmt(d)
    elif len(w) == 3 and w[1] == "add" and ok:
        try: res = fmt(d + datetime.timedelta(days=n))
        except OverflowError: res = "out of range"
    elif len(w) == 3 and w[1] == "addm" and ok:
        total = d.year * 12 + (d.month - 1) + n
        ny, nm = total // 12, total % 12 + 1
        if total < 12 or ny > 9999: res = "out of range"
        else: res = fmt(datetime.date(ny, nm, min(d.day, calendar.monthrange(ny, nm)[1])))
    elif len(w) == 3 and w[1] == "diff" and parse(w[2]) is not None:
        res = "%d days" % (parse(w[2]) - d).days
    else: res = "bad line"
    print(line + " => " + res)
