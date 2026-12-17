import re
BIG = 9223372036854775807
def try_int(t):
    s = t.strip(" ")
    if not re.fullmatch(r"[+-]?[0-9]+", s): return (0, False)
    v = int(s)
    if v < -BIG - 1 or v > BIG: return (0, False)
    return (v, True)
fields = ["42", " -12 ", "+7", "--7", "12x", "", "9223372036854775807",
          "-9223372036854775808", "9223372036854775808", "-9223372036854775809",
          "0", "-0", "3.5", " 8"]
nums = [v for v, ok in map(try_int, fields) if ok]
bad = sum(1 for f in fields if not try_int(f)[1])
def extremes(xs):
    lo, hi = BIG, -BIG - 1
    for x in xs: lo = min(x, lo); hi = max(hi, x)
    return lo, hi
lo, hi = extremes(nums)
n = len(nums); neg = sum(1 for x in nums if x < 0); even = all(x % 2 == 0 for x in nums)
b = lambda v: "true" if v else "false"
print("".join("%d " % x for x in nums))
print(bad, lo, hi)
print(n, neg, b(even))
e = extremes([])
print(e[0], e[1], b(e[0] == BIG), 0, "true")
print(-5, 5)
