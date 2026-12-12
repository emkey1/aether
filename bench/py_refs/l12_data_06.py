s = "a quick brown fox jumps over the lazy dog while seven tired owls watch"
ws = s.split(" ")
c = {}
for w in ws:
    c[len(w)] = c.get(len(w), 0) + 1
print('{' + ','.join('"%d":%d' % (k, c[k]) for k in sorted(c)) + '}')
mx = max(len(w) for w in ws)
print('[' + ','.join('"%s"' % w for w in ws if len(w) == mx) + ']')
