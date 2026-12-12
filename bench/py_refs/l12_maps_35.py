raw = ["Go", "rust", "go", "Aether", "rust", "zig", "GO", "aether", "c"]
def unique(xs):
    out = []
    for x in xs:
        if x not in out:
            out.append(x)
    return out
print(f"raw distinct={len(unique(raw))}")
clean = unique([x.lower() for x in raw])
print(f"clean ({len(clean)}): " + " ".join(clean))
print("sorted: " + " ".join(sorted(clean)))
