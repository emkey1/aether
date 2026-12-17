import sys
def try_int(t):
    t = t.strip(" \t\r\n\f\v")
    s = t[1:] if t[:1] in "+-" else t
    if s == "" or not all(c in "0123456789" for c in s): return 0, False
    v = int(t)
    if v < -2**63 or v >= 2**63: return 0, False
    return v, True
accts = []; index = {}; declined = {}; minted = 0
def tdiv(a, b):
    q = abs(a) // abs(b)
    return q if (a >= 0) == (b >= 0) else -q
for raw in sys.stdin.read().split("\n"):
    w = raw.strip(" \t\r\n\f\v").split(" ")
    cmd = w[0]; why = ""
    if cmd == "": continue
    if cmd == "interest" and len(w) == 2:
        bps, ok = try_int(w[1])
        if not ok or bps < 0: why = "amount"
        else:
            for a in accts:
                gain = tdiv(a["balance"] * bps, 10000)
                if gain > 0:
                    a["balance"] += gain; a["hist"].append(gain); minted += gain
            print("interest %dbps applied" % bps)
    elif len(w) < 3: why = "syntax"
    else:
        amt, ok = try_int(w[-1]); who = w[1]
        if not ok or (amt <= 0 and cmd != "open") or amt < 0: why = "amount"
        elif cmd == "open":
            if who in index: why = "duplicate"
            else:
                index[who] = len(accts); accts.append({"owner": who, "balance": 0, "hist": []})
                if amt > 0:
                    accts[index[who]]["balance"] += amt; accts[index[who]]["hist"].append(amt); minted += amt
                print("open %s %d" % (who, amt))
        elif who not in index: why = "unknown"
        elif cmd == "deposit":
            a = accts[index[who]]; a["balance"] += amt; a["hist"].append(amt); minted += amt
            print("deposit %s %d -> %d" % (who, amt, a["balance"]))
        elif cmd == "withdraw":
            a = accts[index[who]]
            if amt > a["balance"]: why = "funds"
            else:
                a["balance"] -= amt; a["hist"].append(-amt); minted -= amt
                print("withdraw %s %d -> %d" % (who, amt, a["balance"]))
        elif cmd == "transfer" and len(w) == 4:
            if w[2] not in index: why = "unknown"
            elif w[2] == who: why = "self"
            elif amt > accts[index[who]]["balance"]: why = "funds"
            else:
                s = accts[index[who]]; d = accts[index[w[2]]]
                s["balance"] -= amt; s["hist"].append(-amt)
                d["balance"] += amt; d["hist"].append(amt)
                print("transfer %s -> %s %d" % (who, w[2], amt))
        else: why = "syntax"
    if why:
        declined[why] = declined.get(why, 0) + 1
        print("declined (%s): %s" % (why, raw.strip(" \t\r\n\f\v")))
total = sum(a["balance"] for a in accts)
print("total %d minted %d balanced %s" % (total, minted, "true" if total == minted else "false"))
order = sorted(accts, key=lambda a: a["owner"])
order = sorted(order, key=lambda a: a["balance"], reverse=True)
for a in order:
    print("%s:%8d [%s]" % (a["owner"], a["balance"], ",".join(str(x) for x in a["hist"])))
print("".join("%s=%d " % (k, declined[k]) for k in sorted(declined)))
