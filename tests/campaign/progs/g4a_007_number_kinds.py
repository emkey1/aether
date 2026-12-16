import json
J = '{"z": -0, "zr": -0.0, "e1": 1E2, "e2": 1e-2, "e3": 0.5e+1, "e4": 1.5E+3, "e5": 100e-2, "e6": 0e0, "e7": -0e-0, "one": 1.0, "max": 9223372036854775807, "min": -9223372036854775808, "over": 9223372036854775808, "under": -9223372036854775809, "u64": 18446744073709551616, "huge": 12345678901234567890123, "p53": 9007199254740993, "dmax": 1.7976931348623157e308, "dmin": 2.2250738585072014e-308, "tiny": 1e-400, "frac": 0.1, "long": 3.141592653589793238462643383279, "negint": -17, "big_exp": 1E+300}'
INT_MIN, INT_MAX = -2**63, 2**63 - 1
def b(x): return "true" if x else "false"
doc = json.loads(J, parse_int=lambda s: ("int", int(s)), parse_float=lambda s: ("real", float(s)))
for k, (kind, v) in doc.items():
    is_int = kind == "int" and INT_MIN <= v <= INT_MAX
    is_real = not is_int
    as_int = v if is_int else -1
    as_real = float(v)
    print(k, b(is_int), b(is_real), as_int, repr(as_real))
print(len(doc), 9007199254740993 - 9007199254740992, INT_MIN + INT_MAX)
