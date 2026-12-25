"""analyze.py discportbench_01.txt discportbench_02.txt - tables of the mean of the runs, and the largest difference between them."""
import sys

COLS = {"Y": (2, ["requests", "how", "ms a read", "median", "90 %", "most", "files opened"]),
        "K": (2, ["32 KB reads", "within MB", "ms median", "90 %", "most", "seek us"]),
        "Z": (2, ["KB a read", "how", "us a read", "MiB/s"]),
        "V": (2, ["CPU work ms", "how", "picture ms median", "90 %", "most", "late pictures", "pictures/s", "data after ms median",
                  "most", "asked", "still busy"])}
runs = []
for f in sys.argv[1:]:
    t = open(f).read()
    bad = [x for x in t.splitlines() if x.startswith("X,")]
    # build 2: the log thread could not open its file, only that way of "stream" is void
    nolog = bad and all(x == "X,stream: no log written" for x in bad)
    assert "END,complete" in t and "NOT 333" not in t and (not bad or nolog), f
    if nolog:
        print("%s: rows of the log thread left out, it wrote nothing" % f.replace("\\", "/").split("/")[-1])
        t = "\n".join(x for x in t.splitlines() if "a thread writes a log" not in x)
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
        if v[0][0]:
            worst = max(worst, (100 * abs(v[0][0] / v[-1][0] - 1), key))
        print("| " + " | ".join(key.split(",", nk - 1) + ["%g" % round(x, 2) for x in m]) + " |")
    print("\nruns differ at most %.1f %% (%s)" % worst)
