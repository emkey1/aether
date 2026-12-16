import json
d = json.loads('{"north": 120, "south": 75, "east": 120, "west": 40, "central": 95}')
total = sum(d.values())
ranked = sorted(d.items(), key=lambda kv: (-kv[1], kv[0]))
for i, (k, v) in enumerate(ranked, 1):
    print(f"{i}. {k} {v} ({v * 100.0 / total:.1f}%)")
print(f"total {total}")
