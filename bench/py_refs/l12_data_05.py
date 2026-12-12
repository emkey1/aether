names = ["Ada", "Ben", "Cy", "Dee", "Eli"]
grades = [91, 58, 60, 74, 33]
objs = []
for n, g in zip(names, grades):
    objs.append('{"name":"%s","grade":%d,"passed":%s}' % (n, g, 'true' if g >= 60 else 'false'))
print('[' + ','.join(objs) + ']')
p = [n for n, g in zip(names, grades) if g >= 60]
f = [n for n, g in zip(names, grades) if g < 60]
arr = lambda xs: '[' + ','.join('"%s"' % x for x in xs) + ']'
print('{"passed":' + arr(p) + ',"failed":' + arr(f) + '}')
