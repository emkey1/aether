s = ''.join(chr(97 + i % 26) for i in range(2000))
print(sum(range(1, 4001)), len(s), s[:30])
