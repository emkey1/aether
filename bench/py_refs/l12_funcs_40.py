ps = [("Zoë", 412), ("Ana", 87), ("Bartholomew-James", 1250), ("Jürgen", 9), ("Li", 33)]
print(f"{'name':>10} | {'pts':>5}")
for n, p in ps: print(f"{n:>10} | {p:>5}")
print(f"{'total':>10} | {sum(p for _, p in ps):>5}")
