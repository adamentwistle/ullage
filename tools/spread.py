"""Reads trial results and prints the spread for each job as a Markdown table."""
import sys, collections, statistics as st
rows = collections.OrderedDict()
for line in open(sys.argv[1]):
    f = line.rstrip("\n").split("|")
    if len(f) == 10: rows.setdefault(f[0], []).append(f)
rng = lambda v: f"{st.median(v):.0f} ({min(v):.0f} to {max(v):.0f})" if v else ""
wrong_level = wrong_end = 0; averages, worsts = [], []
print("| Job | Runs | Seconds | Level given | Ending heard | Average off, points | Worst off, points |\n|---|---|---|---|---|---|---|")
for name, r in rows.items():
    secs = [float(x[1]) for x in r]; level = sum(int(x[3]) > 0 for x in r); ok = sum(x[5] == x[6] for x in r)
    avg = [float(x[8]) for x in r if float(x[8]) >= 0]; worst = [float(x[9]) for x in r if float(x[9]) >= 0]
    seen = {x[6] for x in r}; averages += avg; worsts += worst
    print(f"| {name} | {len(r)} | {rng(secs)} | {level} of {len(r)} | {', '.join(sorted(seen))} | {rng(avg)} | {rng(worst)} |")
    for x in r:
        if x[5] == "over" and int(x[3]) > 0: wrong_level += 1; print("WRONG LEVEL", x, file=sys.stderr)
        if x[5] != x[6] and x[6] != "none": wrong_end += 1; print("WRONG END", x, file=sys.stderr)
        if x[6] == "none" and x[5] != "none" and float(x[1]) > 12: print("MISSED", x, file=sys.stderr)
print(f"\nRuns: {sum(map(len, rows.values()))}. Levels given to jobs that should have none: {wrong_level}. Wrong endings: {wrong_end}.")
averages.sort(); worsts.sort(); q = lambda v, p: v[min(len(v) - 1, int(p * len(v)))]
print(f"Average distance from true time: median {q(averages,.5):.1f} points, nine in ten under {q(averages,.9):.1f}, largest {averages[-1]:.1f}. Worst moment in a run: median {q(worsts,.5):.1f}, largest {worsts[-1]:.1f}.")
