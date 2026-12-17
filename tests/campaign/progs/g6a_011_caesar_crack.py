def shift_char(c, k):
    kk = k % 26
    o = ord(c)
    if ord("a") <= o <= ord("z"): return chr((o - 97 + kk) % 26 + 97)
    if ord("A") <= o <= ord("Z"): return chr((o - 65 + kk) % 26 + 65)
    return c
def caesar(s, k): return "".join(shift_char(c, k) for c in s)
def tmod(a, b):
    q = abs(a) // abs(b)
    q = q if (a >= 0) == (b >= 0) else -q
    return a - b * q
weights = [0] * 26
for i, c in enumerate("etaoinshrdlu"): weights[ord(c) - 97] = 12 - i
def score(s):
    t = 0
    for c in s.lower() if s.isascii() else "".join(ch.lower() if ch.isascii() else ch for ch in s):
        if c.isascii() and c.isalpha(): t += weights[ord(c) - 97]
    return t
plain = "Attack at Dawn! Meet me near the old mill, 23:59 sharp; café noir."
shifts = [0, 3, -1, 26, 29, -27, 260, -9223372036854775807, 9223372036854775807]
trips = 0
for k in shifts:
    enc = caesar(plain, k); dec = caesar(enc, -k)
    if dec == plain: trips += 1
    print("%21d %2d %s" % (k, (tmod(k, 26) + 26) % 26, enc))
print("round trips %d of %d" % (trips, len(shifts)))
for s in ["Wkh txlfn eurzq ira mxpsv ryhu wkh odcb grj", "", "1234 !?", "Gur frperg vf va gur ervtugf",
          "zzzz", "Xlmw mw e xiwx sj xli iqivkirgc fvsehgewx wcwxiq"]:
    scores = [score(caesar(s, -k)) for k in range(26)]
    best = scores.index(max(scores))
    print("shift %2d score %4d | %s" % (best, scores[best], caesar(s, -best)))
