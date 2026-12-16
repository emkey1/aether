import json
o = json.loads('{"teams": [{"name": "Red", "members": [{"name": "Ann", "skills": ["go", "sql"]}, {"name": "Bo"}, {"name": "Cid", "skills": ["sql", "rust", "go"]}]}, {"name": "Blue"}, {"name": "Green", "members": [{"name": "Dot", "skills": []}, {"name": "Eve", "skills": ["css"]}]}]}')
nos = []
for t in o["teams"]:
    ms = t.get("members", [])
    sk = set()
    for m in ms:
        s = m.get("skills", [])
        if not s: nos.append(m["name"])
        sk.update(s)
    lst = ", ".join(sorted(sk)) if sk else "none"
    print("%s: %d members, %d skills (%s)" % (t["name"], len(ms), len(sk), lst))
print("people without skills: " + ", ".join(nos))
