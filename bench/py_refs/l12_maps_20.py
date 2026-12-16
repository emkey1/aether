h = []
for a in ["open", "type", "bold", "save", "close"]:
    h = [a] + h
h = h[1:]
h = h[1:]
print("history: " + " < ".join(h))
print(f"oldest: {h[-1]}")
print(f"count={len(h)}")
