import os
def app(path, s):
    try:
        with open(path, "a", newline="") as f:
            f.write(s)
        return True
    except OSError:
        return False
with open("events.log", "w") as f:
    pass
events = ["start", "load config", "connect", "stop"]
failed = 0
for n, e in enumerate(events, 1):
    line = "%d %s\n" % (n, e)
    app("events.log", line)
    if not app("backup/events.log", line):
        print("backup failed for event %d" % n)
        failed += 1
print("logged %d events, %d backup writes failed" % (len(events), failed))
with open("events.log", newline="") as f:
    lines = f.read().split("\n")
if lines and lines[-1] == "":
    lines.pop()
for l in lines:
    print("> " + l)
os.remove("events.log")
