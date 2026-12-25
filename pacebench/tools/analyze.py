"""analyze.py pacebench_01.txt pacebench_02.txt - tables of the mean of the runs, and the largest difference between them."""
import sys

COLS = {"C": (1, ["operation", "cycles"]), "W": (2, ["wait us", "how", "late median us", "90 %", "most", "CPU left %"]),
        "L": (2, ["guest waits us", "how", "real us", "turns"]),
        "F": (2, ["load", "how", "frames/s", "deviation ms", "start to screen ms", "work ms", "spun ms", "1 vblank", "2", "3", "4", "5+"]),
        "G": (3, ["step ms", "picture ms", "how", "game speed %", "pictures/s", "most steps"]),
        "B": (1, ["loading", "real ms", "guest ms", "screens drawn"]),
        "R": (2, ["ahead ms", "at the first frame", "30 frames ms", "longest ms", "shortest ms"])}
runs = []
for f in sys.argv[1:]:
    t = open(f).read()
    assert "END,complete" in t and "NOT 333" not in t and "wrong results: 0" in t, f
    d = {}
    for ln in t.splitlines():
        if len(ln) < 2 or ln[1] != "," or ln[0] not in COLS:
            continue
        nk, head = COLS[ln[0]]
        # names may hold commas: numbers are taken from the right
        p = ln[2:].rsplit(",", len(head) - nk)
        d.setdefault(ln[0], {})[p[0]] = [float(x) for x in p[1:]]
    runs.append(d)
for k, (nk, head) in COLS.items():
    print("\n| " + " | ".join(head) + " |\n|" + "---|" * len(head))
    worst = (0, "")
    for key in runs[0][k]:
        v = [r[k][key] for r in runs]
        m = [sum(x) / len(x) for x in zip(*v)]
        if v[0][0] and k != "W":
            worst = max(worst, (100 * abs(v[0][0] / v[-1][0] - 1), key))
        print("| " + " | ".join(key.split(",", nk - 1) + ["%g" % round(x, 2) for x in m]) + " |")
    if k != "W":
        print("\nruns differ at most %.1f %% (%s)" % worst)
