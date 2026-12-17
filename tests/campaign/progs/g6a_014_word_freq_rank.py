import sys
text = sys.stdin.read()
def alpha(c): return c.isascii() and c.isalpha()
words = []; cur = []
for i, ch in enumerate(text):
    keep = alpha(ch)
    if ch == "'" and cur and i + 1 < len(text) and alpha(text[i + 1]): keep = True
    if keep: cur.append(ch.lower())
    elif cur: words.append("".join(cur)); cur = []
if cur: words.append("".join(cur))
counts = {}; longest = ""
for w in words:
    counts[w] = counts.get(w, 0) + 1
    if len(w) > len(longest): longest = w
ranked = sorted(counts.items(), key=lambda e: e[0])
ranked = sorted(ranked, key=lambda e: e[1], reverse=True)
hapax = sum(1 for v in counts.values() if v == 1)
print("words %d unique %d hapax %d longest '%s'" % (len(words), len(counts), hapax, longest))
rank = 0
for i, (w, n) in enumerate(ranked):
    if i == 0 or n != ranked[i - 1][1]: rank = i + 1
    if rank > 6: break
    print("%3d. %s%s%3d %s" % (rank, w, " " * (12 - len(w)), n, "*" * n))
seen = []
for w in words:
    if w not in seen: seen.append(w)
print("first five: " + " ".join(seen[:min(5, len(seen))]))
