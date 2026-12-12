b = "Hello, Aether!\nTab:\there\nÉ=café\n".encode("utf-8")
for off in range(0, len(b), 8):
    chunk = b[off:off + 8]
    hx = " ".join("%02x" % x for x in chunk)
    hx = hx + "   " * (8 - len(chunk))
    assert len(hx) == 23
    asc = "".join(chr(x) if 32 <= x <= 126 else "." for x in chunk)
    print("%04x: %s  |%s|" % (off, hx, asc))
print("total %d bytes" % len(b))
