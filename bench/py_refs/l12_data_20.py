import json
posts = json.loads('[{"title": "Intro", "tags": ["news", "aether"]}, {"title": "Draft"}, {"title": "Release", "tags": ["aether", "release", "news"]}, {"title": "Notes", "tags": []}, {"title": "Patch", "tags": ["release", "fix", "aether"]}]')
cnt = {}
un = 0
for p in posts:
    tags = p.get("tags", [])
    print("%s [%s]" % (p["title"], ",".join(tags)))
    if not tags: un += 1
    for t in tags:
        cnt[t] = cnt.get(t, 0) + 1
for t, c in cnt.items():
    print("%s: %d" % (t, c))
print("untagged: %d" % un)
