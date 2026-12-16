lst = []
def req(p):
    if p in lst:
        lst.remove(p); lst.insert(0, p); return True
    lst.insert(0, p)
    if len(lst) > 3: lst.pop()
    return False
h = m = 0
for p in "home news home mail news maps home news shop home".split():
    if req(p):
        h += 1; print(f"hit {p} -> [{','.join(lst)}]")
    else:
        m += 1; print(f"miss {p} -> [{','.join(lst)}]")
print(f"hits={h} misses={m}")
