import os, sys
cats = [("food", [12, 30, 8]), ("tools/misc", [5, 5]), ("rent", [900]), ("fuel", [40, 45])]
saved = []
for name, xs in cats:
    path = "cat_%s.txt" % name
    try:
        with open(path, "w", newline="") as f:
            f.write("%s=%d\n" % (name, sum(xs)))
        print("saved " + path); saved.append(path)
    except OSError:
        print("could not save " + path)
print("saved %d of %d files" % (len(saved), len(cats)))
for p in saved:
    with open(p, newline="") as f:
        sys.stdout.write(f.read())
    os.remove(p)
