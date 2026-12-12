roster = [("Mia", 88, 1), ("Ben", 95, 0), ("Ava", 88, 3), ("Leo", 72, 0), ("Zoe", 95, 2)]
def adjusted(s): return s[1] - 2 * s[2]
def grade(p): return "A" if p >= 90 else ("B" if p >= 80 else "C")
ranked = sorted(roster, key=lambda s: -s[1])
for i, s in enumerate(ranked, 1):
    a = adjusted(s)
    print(f"{i}. {s[0]} {a} {grade(a)}")
print(f"class average: {sum(adjusted(s) for s in roster) / len(roster):.2f}")
