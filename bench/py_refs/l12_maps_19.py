road = {"name": "road", "songs": []}
for s in ["Hey", "Run", "Go"]:
    road["songs"] += [s]
chill = {"name": "chill", "songs": []}
for s in ["Rain", "Hey", "Moon"]:
    chill["songs"] += [s]
mix = {"name": "mix", "songs": []}
mix["songs"] += road["songs"]
mix["songs"] += chill["songs"]
for p in [road, chill, mix]:
    print(f"{p['name']} ({len(p['songs'])}): {', '.join(p['songs'])}")
print(f"distinct in mix: {len(set(mix['songs']))}")
