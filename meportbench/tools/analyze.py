"""analyze.py LOG... - tables of MEPORTBENCH, means of the runs. Markdown to stdout. ms at 333 MHz."""
import sys

KEYS = {"J": 2, "Q": 2, "S": 3, "T": 3}
R, paths = {t: {} for t in KEYS}, sys.argv[1:]
for p in paths:
    txt = open(p, encoding="latin-1").read().split("\n")
    assert "END,complete" in txt, p + " is not complete"
    for ln in txt:
        if ln.startswith("X,") or "EMULATOR" in ln:
            print("ATTENTION %s: %s" % (p, ln))
        f = ln.split(",")
        if f[0] in KEYS and ln[1:2] == ",":
            k = KEYS[f[0]]
            R[f[0]].setdefault(tuple(f[1:1 + k]), []).append([None if x == "-" else float(x) for x in f[1 + k:]])
spread = {}
for t, d in R.items():
    for k, v in d.items():
        assert len(v) == len(paths), k
        for c in zip(*v):
            if c[0] and min(c) > 0:
                spread[t] = max(spread.get(t, (0,)), (100 * (max(c) / min(c) - 1), k))
        d[k] = [None if c[0] is None else sum(c) / len(c) for c in zip(*v)]


def table(*h):
    print("\n| " + " | ".join(h) + " |\n" + "|---" * len(h) + "|")


def row(*c):
    print("| " + " | ".join(str(x) for x in c) + " |")


def ms(x):
    return "-" if x is None else "%.3f" % (x / 333000)


def pc(a, b):
    return "%+.1f %%" % (100 * (a / b - 1)) if a and b else "-"


table("job", "main CPU ms", "ME ms", "ME against main", "ME, output uncached ms", "start to finish ms", "main CPU's part, us")
for (n, _b), (a, e, c, u, s, w) in R["J"].items():
    m = (a + c) / 2
    row(n, ms(m), ms(e), pc(e, m), ms(u), ms(w), "-" if s is None else "%.1f" % (s / 333))
table("meshes", "caches", "main CPU does it, us", "main CPU's part, us", "push to done, us", "saved main CPU time", "then reading its own 8 KB, us")
for (n, h), (a, c, s, w, g) in R["Q"].items():
    row(n, h, "%.1f" % ((a + c) / 666), "%.1f" % (s / 333), "%.1f" % (w / 333), pc(s, (a + c) / 2), "%.1f" % (g / 333))
table("main CPU's code", "ME's code", "how", "main CPU alone ms", "this ms", "times faster", "main CPU busy ms", "units by the ME")
for (m, e, h), (a, t, c, o, u) in R["S"].items():
    row(m, e, h, ms((a + c) / 2), ms(t), "%.2f" % ((a + c) / 2 / t), ms(o), "%.0f" % u)
table("GE", "ME", "main CPU", "main cycles a unit", "slower than alone", "ME cycles a unit", "slower than alone", "GE ms", "slower than alone")
T = R["T"]
for (g, e, m), (a, b, w) in T.items():
    a0, b0 = T["-", "nothing", m][0], T["-", e, "nothing"][1]
    row(g, e, m, "%.0f" % a, pc(a, a0), "%.0f" % b if b else "-", pc(b, b0), "%.2f" % (w / 1000) if g != "-" else "-",
        pc(w, T[g, "nothing", "nothing"][2]) if g != "-" else "-")
print("\nlargest difference between the runs: " + ", ".join("%s %.1f %% (%s)" % (t, x[0], ", ".join(x[1])) for t, x in spread.items()))
