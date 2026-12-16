def area(w, h): return w * h
def per(w, h): return 2 * (w + h)
print(f"3x4 area={area(3,4)} perimeter={per(3,4)}")
print(f"square 5 width=5 area={area(5,5)}")
print(f"2x7 scaled by 3 area={area(6,21)}")
print(f"perimeters 1..4 total={sum(per(s,s) for s in range(1,5))}")
