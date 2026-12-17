import sys, heapq
h = []; jobs = []; maxsize = 0
for line in sys.stdin.read().split("\n"):
    w = line.split(" ")
    if w[0] == "push" and len(w) == 3:
        def pint(t):
            t = t.lstrip(" ")
            sign = 1
            if t[:1] in "+-":
                sign = -1 if t[0] == "-" else 1; t = t[1:]
            d = ""
            for c in t:
                if c.isdigit(): d += c
                else: break
            return sign * int(d) if d else 0
        j = (pint(w[2]), len(jobs), w[1]); jobs.append(j)
        heapq.heappush(h, j); maxsize = max(maxsize, len(h))
    elif w[0] in ("pop", "peek"):
        if not h: print("%s: empty" % w[0])
        else:
            top = h[0]
            print("%s: %s (%d)" % (w[0], top[2], top[0]))
            if w[0] == "pop": heapq.heappop(h)
    elif w[0] == "size":
        print("size: %d" % len(h))
out = "drain:"
while h: out += " " + heapq.heappop(h)[2]
print(out)
print("pushed %d max size %d" % (len(jobs), maxsize))
