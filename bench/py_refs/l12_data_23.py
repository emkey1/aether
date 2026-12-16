t = "Grüße, 世界!"
b = t.encode("utf-8")
print(" ".join("%02X" % x for x in b))
print("bytes=%d chars=%d" % (len(b), len(t)))
print("sum mod 256 = %d" % (sum(b) % 256))
