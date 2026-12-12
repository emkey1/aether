from bisect import bisect_left
cut = [60, 70, 80, 90]
grades = ["F", "D", "C", "B", "A"]
cnt = {g: 0 for g in grades}
for s in [59, 60, 74, 89, 90, 100, 0, 81]:
    # score >= cutoff counts; lower_bound(cut, s+1) = number of cutoffs <= s
    g = grades[bisect_left(cut, s + 1)]
    cnt[g] += 1
    print(f"{s} {g}")
print(f"counts: A={cnt['A']} B={cnt['B']} C={cnt['C']} D={cnt['D']} F={cnt['F']}")
