import zlib
for t in ["Wikipedia", "Ünïcödé", "naïve café", "abc"]:
    b = t.encode("utf-8")
    a, s = 1, 0
    for x in b:
        a = (a + x) % 65521
        s = (s + a) % 65521
    c = s * 65536 + a
    assert c == zlib.adler32(b)
    print("%s: bytes=%d adler32=%d (%08x)" % (t, len(b), c, c))
