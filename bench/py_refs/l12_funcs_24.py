for d in ["2026-12-05", "2025-01-31", "1999-07-04"]:
    t = d
    t = t[:5] + "01" + t[7:]
    t = t[:8] + "01" + t[10:]
    ms = t
    t = d
    t = "Y" + t[2:4] + t[4:]
    sh = t
    t = d
    t = t[:4] + t[5:]
    t = t[:6] + t[7:]
    cp = t
    print(f"{d} month-start={ms} short={sh} compact={cp}")
