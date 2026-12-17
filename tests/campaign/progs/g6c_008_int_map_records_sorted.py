class Emp:
    def __init__(s, name, age, pay): s.name, s.age, s.pay = name, age, pay
staff = {}
staff[30] = Emp("cy", 41, 3.5)
staff[-5] = Emp("Bo", 29, -1.25)
staff[0] = Emp("al", 41, 10.0)
staff[9223372036854775807] = Emp("dee", 29, 3.5)
staff[-9223372036854775807 - 1] = Emp("Eve", 35, 0.0)
staff[7] = Emp("fay", 41, 2.75)
staff[30] = Emp("cyd", 52, 3.5)
del staff[-5]
staff[-5] = Emp("Bob", 29, -1.25)
staff[7].pay *= 2.0
ks = list(staff.keys())
b = lambda v: "true" if v else "false"
print("".join("%d:%s " % (k, staff[k].name) for k in staff))
print("".join("%d " % k for k in sorted(ks)))
print("".join("%d " % staff[k].age for k in sorted(ks, reverse=True)))
print(len(staff), b(0 in staff), b(1 in staff), b(-5 not in staff), staff.get(99, Emp("none", 0, 0.0)).name)
es = list(staff.values())
by_age = sorted(es, key=lambda e: e.age)
by_pay = sorted(es, key=lambda e: -e.pay)       # stable descending
by_name = sorted(es, key=lambda e: e.name)
by_age_name = sorted(sorted(es, key=lambda e: e.name), key=lambda e: -e.age)
by_age[0].age = 30
n = lambda xs: ",".join(e.name for e in xs)
print(n(es)); print(n(by_age)); print(n(by_pay)); print(n(by_name)); print(n(by_age_name))
print(staff[-5].age, es[-1].age, staff[9223372036854775807].age, es[2].age)
