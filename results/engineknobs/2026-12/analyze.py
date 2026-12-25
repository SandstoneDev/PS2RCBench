"""analyze.py - the table of ENGINEKNOBS from windows.csv: every stage against its controls, ms = 1000 / mean fps.
Reference: the nearest control of the same density before and after the stage, averaged."""
import csv
import os

rows = list(csv.reader(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "windows.csv"))))[1:]
S = []
for c, n, test, dens, people, cars, win in rows:
    w = [float(x) for x in win.split()]
    assert len(w) == 12
    S.append(dict(c=c, n=int(n), test=test, d=int(dens), p=float(people), k=float(cars), ms=12000 / sum(w), fps=sum(w) / 12))
print("| chain, stage | test | density | people, cars | fps | reference ms | ms | change ms | fps % |\n|" + "---|" * 9)
for s in S:
    ctl = [x for x in S if x["c"] == s["c"] and x["d"] == s["d"] and x["test"] == "CTRL" and x is not s]
    near = [max((x for x in ctl if x["n"] < s["n"]), key=lambda x: x["n"], default=None),
            min((x for x in ctl if x["n"] > s["n"]), key=lambda x: x["n"], default=None)]
    near = [x for x in near if x]
    line = "| %s%d | %s | %d | %.1f, %.1f | %.2f |" % (s["c"], s["n"], s["test"], s["d"], s["p"], s["k"], s["fps"])
    if s["test"] == "CTRL" or not near:
        print(line + " | %.1f | | |" % s["ms"])
    else:
        r = 1000 / (sum(x["fps"] for x in near) / len(near))
        print(line + " %.1f | %.1f | %+.1f | %+.1f |" % (r, s["ms"], s["ms"] - r, 100 * (r / s["ms"] - 1)))
print("\ncontrols:")
for c in "ABC":
    for d in (0, 25):
        v = [x for x in S if x["c"] == c and x["d"] == d and x["test"] == "CTRL"]
        m = [x["ms"] for x in v]
        print("- chain %s, density %d: %d stages, %.1f to %.1f ms, mean %.1f; %.1f people, %.1f cars" % (
            c, d, len(v), min(m), max(m), sum(m) / len(m), sum(x["p"] for x in v) / len(v), sum(x["k"] for x in v) / len(v)))
