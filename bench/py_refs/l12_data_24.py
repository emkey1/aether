data = [0, 0, 0, 7, 7, 255, 1, 1, 1, 1, 9]
runs = []
i = 0
while i < len(data):
    j = i
    while j < len(data) and data[j] == data[i]:
        j += 1
    runs.append((j - i, data[i]))
    i = j
print(" ".join("%dx%d" % r for r in runs))
enc = []
for c, b in runs:
    enc += [c, b]
print("encoded length=%d" % len(enc))
dec = []
for k in range(0, len(enc), 2):
    dec += [enc[k + 1]] * enc[k]
print("decoded length=%d match=%s" % (len(dec), 'true' if dec == data else 'false'))
