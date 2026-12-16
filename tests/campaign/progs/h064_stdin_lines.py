import sys
data = sys.stdin.read()
lines = data.split("\n")
first, second = lines[0], lines[1]
rest_lines = lines[2:]
# read_all_stdin: the rest, each line ending in "\n" (guide), so a final line gets one
rest = "".join(l.rstrip("\r") + "\n" for l in rest_lines)
parts = rest.split("\n")
print("[" + first + "] [" + second + "]", len(parts))
print("".join("<" + p + ">" for p in parts))
print("[]", 0)
