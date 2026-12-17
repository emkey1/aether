import math
def cmod(a, b):
    # Aether's % takes the dividend's sign (full:333)
    return int(math.fmod(a, b))
grid = [[0] * 3 for _ in range(3)]
grid[1][2] = 5
made = 1  # [seed(); 4]: v evaluated once
print("0 1x true " + "".join(str(grid[i][2]) for i in range(3)) + " 4141 " + str(made))
a = 17; a += 5; a -= 30; a *= -3; a = cmod(a, 7)
m = cmod(-17, 5)
r = 2.0; r /= 8.0; r *= 3.0; r -= 0.125
s = "ab" + str(a)
xs = [1, 2, 3]; xs[0] += 10; xs[2] *= xs[1]
g = [[1, 2], [3, 4]]; g[1][0] -= 5
n = 0; n += 3; n *= 4
ar = 1.0 / 4.0
k = cmod(1 + 9, 4)
print(a, a, m, r, r, s, "".join(map(str, xs)), g[1][0], n, ar, "z", k)
