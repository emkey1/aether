import os
vals = bytes((i * i) % 256 for i in range(20))
def save(path):
    try:
        with open(path, "wb") as f:
            f.write(vals)
        return True
    except OSError:
        return False
print("save squares.bin: %s" % ("true" if save("squares.bin") else "false"))
print("save nowhere/squares.bin: %s" % ("true" if save("nowhere/squares.bin") else "false"))
with open("squares.bin", "rb") as f:
    ld = f.read()
print("loaded %d bytes, same=%s" % (len(ld), "true" if ld == vals else "false"))
print("sum=%d" % sum(ld))
print("last four: " + " ".join(str(x) for x in ld[-4:]))
try:
    os.remove("squares.bin"); ok = True
except OSError:
    ok = False
print("removed=%s" % ("true" if ok else "false"))
