import sys
lines = sys.stdin.read().split("\n")
bal = 1000
for line in lines:
    if line == "": break
    parts = line.split(":")
    ok = len(parts) == 2 and parts[1].strip().lstrip("+-").isdigit()
    if not ok:
        print("skip [%s]" % line); continue
    who = parts[0].strip(); amt = int(parts[1])
    if not (amt > 0 and amt <= bal):
        break  # @pre fails: CON-001, nothing more on stdout
    bal -= amt
    print("%s paid %d, left %5d" % (who, amt, bal))
