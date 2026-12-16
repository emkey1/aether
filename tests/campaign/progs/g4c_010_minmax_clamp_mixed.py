inf = float("inf")
mn, mx = -2**63, 2**63 - 1

def clamp(x, lo, hi):
    # since 2026-12-16-2 the guide: with lo > hi, lo for x < lo and hi otherwise
    return lo if x < lo else hi if x > hi else x

def real(v):
    return repr(float(v))

print(real(min(2, 3.5)), real(max(2, 3.5)), real(clamp(5, 0.5, 2)), clamp(5, 10, 0), real(clamp(5.5, 3, 1)), real(min(inf, 1)), real(max(-inf, mn)))
print(real(min(2, 3.5)), real(max(7, -0.5)), real(clamp(-3, 0.0, 1.0)), min(mn, mx), max(mn, mx), clamp(mx, mn, 0))
print("true", "false", real(clamp(2.5, 1.0, 2.0)), clamp(0, -5, 5), real(clamp(-9.5, -1.5, -1.5)), clamp(-9, 3, -3))
