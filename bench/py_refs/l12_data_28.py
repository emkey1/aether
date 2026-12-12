import os
def try_write(path, s, mode):
    try:
        with open(path, mode, newline="") as f:
            f.write(s)
        return True
    except OSError:
        return False
r = try_write("report.txt", "alpha\nbeta\ngamma\n", "w")
print("write report.txt: %s" % ("ok" if r else "failed"))
r = try_write("report.txt", "delta\nepsilon\n", "a")
print("append report.txt: %s" % ("ok" if r else "failed"))
r = try_write("missing_dir/report.txt", "alpha\nbeta\ngamma\n", "w")
print("write missing_dir/report.txt: %s" % ("ok" if r else "failed"))
r = try_write("missing_dir/log.txt", "delta\nepsilon\n", "a")
print("append missing_dir/log.txt: %s" % ("ok" if r else "failed"))
with open("report.txt", newline="") as f:
    lines = f.read().split("\n")
if lines and lines[-1] == "":
    lines.pop()
for i, l in enumerate(lines, 1):
    print("%d: %s" % (i, l))
print("lines=%d" % len(lines))
try:
    os.remove("report.txt"); ok = True
except OSError:
    ok = False
print("deleted: %s" % ("true" if ok else "false"))
