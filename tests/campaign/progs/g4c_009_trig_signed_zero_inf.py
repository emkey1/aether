import math as m
inf = float("inf")
nz = -0.0
r = repr
print(*map(r, [m.sin(nz), m.cos(nz), m.tan(nz), m.asin(nz), m.atan(nz), m.acos(1.0), m.asin(1.0), m.acos(-1.0)]))
print(*map(r, [m.atan2(0.0, nz), m.atan2(nz, nz), m.atan2(nz, 0.0), m.atan2(0.0, 0.0), m.atan2(1.0, 0.0), m.atan2(-1.0, nz)]))
print(*map(r, [m.atan2(nz, -inf), m.atan2(inf, inf), m.atan2(-inf, 1.0), m.atan2(1.0, inf), m.atan2(-1.0, -inf), m.atan2(1, -1), m.atan2(-3, 0)]))
print(*map(r, [m.atan(inf), m.atan(-inf), m.atan(1e300), m.atan(1), m.sin(0), m.cos(0), m.sin(1e22), m.cos(1e22)]))
print(*map(r, [m.sinh(nz), m.cosh(nz), m.tanh(nz), m.tanh(inf), m.tanh(-inf), m.tanh(20.0), m.sinh(inf), m.sinh(-inf), m.cosh(-inf), m.sinh(1e-300)]))
