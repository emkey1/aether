mins = 545
for a in [0, 75, 600, 241, 59]:
    mins += a
    h = (mins // 60) % 24; m = mins % 60
    print(f"+{a} -> {h:02d}:{m:02d} (minute {m})")
