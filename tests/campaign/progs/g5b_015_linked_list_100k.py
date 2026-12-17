vals = [i * 3 % 1000 for i in range(100000)]   # build order; list head is the last
lst = vals[::-1]
cnt = len(lst)
total = sum(lst)
first_before = lst[0]
lst = lst[::-1]   # reversed in place: head is now vals[0]
lst.insert(50000, -1)
h = 0
for v in lst:
    h = (h * 7 + v + 2) % 1000000007
print("true", cnt, total, first_before, lst[0], len(lst))
print("true", "true", lst[50000], lst[50001], h)
