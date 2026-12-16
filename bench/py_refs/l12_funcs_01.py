def rev(xs):
    i, j = 0, len(xs) - 1
    n = 0
    while i < j:
        xs[i], xs[j] = xs[j], xs[i]
        n += 1; i += 1; j -= 1
    return n
a = [3, 1, 4, 1, 5, 9, 2, 6]
b = [10, 20, 30, 40, 50]
t = rev(a) + rev(b) + rev(b)
print("a:" + "".join(" " + str(x) for x in a))
print("b:" + "".join(" " + str(x) for x in b))
print(f"swaps={t}")
