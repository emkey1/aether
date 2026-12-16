def b(x): return "true" if x else "false"
import string
def cls(t, chars): return len(t) > 0 and all(c in chars for c in t)
D = string.digits
A = string.ascii_letters
S = " \t\n\r\x0c\x0b"
U = string.ascii_uppercase
L = string.ascii_lowercase
def up(t): return "".join(c.upper() if c in L else c for c in t)
def lo(t): return "".join(c.lower() if c in U else c for c in t)
ts = ["", "0123456789", "+1", "٣", "abcXYZ", "é", "ÀB", "a1", "a_1", "AB1", "ab ", " \t", " ", "Z", "z", "ß", "\U0001F600", "١٢"]
for t in ts:
    print("[" + t + "] " + b(cls(t, D)) + b(cls(t, A)) + b(cls(t, D + A)) + b(cls(t, S)) + b(cls(t, U)) + b(cls(t, L)) + " " + up(t) + "|" + lo(t) + "|" + b(True))
s = "straße Ünïcode É ABC xyz"
print(up(s) + "|" + lo(s) + "|" + b(lo(up(s)) == lo(s)))
