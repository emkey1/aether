import bisect
alphabet = ["a", "b", "z", "A", "é", "€", "\U0001F600", " ", "~"]
words = []
seed = 4242
for i in range(50000):
    seed = (seed * 1103515245 + 12345) % 2147483648
    ln = seed % 7
    w = ""
    for k in range(ln):
        seed = (seed * 1103515245 + 12345) % 2147483648
        w += alphabet[(seed // 65536) % 9]
    words.append(w)
s = sorted(words)
d = sorted(words, reverse=True)
counts = {}
for w in words:
    counts[w] = counts.get(w, 0) + 1
ks = sorted(counts)
empties = words.count("")
def bs(a, v):
    i = bisect.bisect_left(a, v)
    return i if i < len(a) and a[i] == v else -1
print(len(s), empties, len(counts), len(dict.fromkeys(words)))
print("[" + s[empties] + "] [" + s[49999] + "] [" + d[0] + "] [" + d[49999] + "]")
print("[" + min(words) + "] [" + max(words) + "] [" + ks[1] + "] [" + ks[-1] + "]")
print(bs(s, "a"), bs(s, "aé"), bs(s, "zzzzzzz"), bisect.bisect_left(s, "b"))
print(counts.get("a", 0), counts.get("\U0001F600", 0), counts.get("€" * 7, 0))
print("|".join(s[20000:20005]), "/", "|".join(d[100:103]))
