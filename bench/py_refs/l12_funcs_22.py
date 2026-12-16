line = ["a", "b", "c", "d", "e", "f", "g"]
def show(): print(" ".join(line) + f" | {len(line)}")
line[2:2] = ["X", "Y"]; show()
line[0:1] = []; show()
n = len(line); line[n:n] = ["END"]; show()
line[3:6] = ["mid"]; show()
line[:2] = ["start"]; show()
