import sys
def tdiv(a, b):
    q = abs(a) // abs(b)
    return q if (a >= 0) == (b >= 0) else -q
def run(src, pid):
    code = []; labels = {}
    for raw in src:
        line = raw
        if ";" in line: line = line[:line.index(";")]
        line = line.strip(" \t\r\n\f\v")
        if line == "": continue
        if line.endswith(":"): labels[line[:-1]] = len(code)
        else: code.append([p for p in line.split(" ") if p != ""])
    st = []; err = ""; out = []; pc = 0; steps = 0
    def pop():
        nonlocal err
        if not st: err = "stack underflow"; return 0
        return st.pop()
    while pc < len(code) and err == "":
        steps += 1
        if steps > 5000: err = "step limit"; break
        ins = code[pc]; op = ins[0]; pc += 1
        if op == "push": st.append(int(ins[1].strip()))
        elif op == "pop": pop()
        elif op == "dup":
            v = pop()
            if err == "": st.append(v); st.append(v)
        elif op == "swap": b = pop(); a = pop(); st.append(b); st.append(a)
        elif op == "over": b = pop(); a = pop(); st += [a, b, a]
        elif op == "print": out.append(str(pop()))
        elif op == "halt": break
        elif op in ("jmp", "jz"):
            if ins[1] not in labels: err = "unknown label " + ins[1]
            elif op == "jmp" or pop() == 0: pc = labels[ins[1]]
        else:
            b = pop(); a = pop()
            if err: break
            if op == "add": st.append(a + b)
            elif op == "sub": st.append(a - b)
            elif op == "mul": st.append(a * b)
            elif op in ("div", "mod") and b == 0: err = "division by zero"
            elif op == "div": st.append(tdiv(a, b))
            elif op == "mod": st.append(a - b * tdiv(a, b))
            else: err = "bad op " + op
    s = "prog %d: out [%s] depth %d steps %d" % (pid, " ".join(out), len(st), steps)
    if err: s += " error: %s at %d" % (err, pc - 1)
    print(s)
block = []; pid = 0
for line in sys.stdin.read().split("\n"):
    if line.strip(" \t\r\n\f\v") == "---":
        pid += 1; run(block, pid); block = []
    else: block.append(line)
pid += 1; run(block, pid)
