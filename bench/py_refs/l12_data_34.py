import json
d = json.loads('{"base": "USD", "€": 0.92, "£": 0.79, "¥": 151.25}')
print(f"base {d['base']}")
for p in [10.0, 24.0, 99.99]:
    print(f"${p:.2f} = €{p * d['€']:.2f} = £{p * d['£']:.2f}")
print(f"¥ per €: {d['¥'] / d['€']:.2f}")
print(f"₩ listed: {'true' if '₩' in d else 'false'}")
