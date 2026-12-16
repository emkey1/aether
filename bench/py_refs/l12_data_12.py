texts = ["naïve café", "a\\b", 'quote: "x"', "multi\nline\ntext", ""]
tot = 0
for t in texts:
    lit = '"' + t.replace('\\', '\\\\').replace('"', '\\"').replace('\n', '\\n') + '"'
    tot += len(lit)
    print("%s raw=%d escaped=%d" % (lit, len(t), len(lit)))
print("total escaped=%d" % tot)
