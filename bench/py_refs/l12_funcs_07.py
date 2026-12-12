stock = [5, 0, 12, 3]
def sell(s, n):
    if stock[s] >= n:
        stock[s] -= n; return True
    return False
def restock(s, n):
    stock[s] += n
failed = 0
ops = [("s",0,3),("s",1,1),("r",1,4),("s",1,2),("s",2,12),("s",3,4),("r",3,2),("s",3,5)]
for op, s, n in ops:
    if op == "s":
        if sell(s, n): print(f"sell slot {s} x{n}: ok")
        else:
            failed += 1; print(f"sell slot {s} x{n}: out of stock")
    else:
        restock(s, n); print(f"restock slot {s} x{n}")
print("stock:" + "".join(f" {x}" for x in stock))
print(f"failed={failed}")
