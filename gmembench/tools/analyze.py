"""analyze.py MAIN_LOG [MAIN_LOG ...] [-- FILL_LOG ...] - tables from gmembench_NN.txt and gmembench_fill_NN.txt of one
build. Mean of the runs and the largest difference between them. Refuses incomplete logs and logs with different rows."""
import sys


def load(path):
    rows, end = {}, None
    for ln in open(path, encoding="utf-8", errors="replace"):
        f = ln.strip().split(",")
        if f[0] == "R" and len(f) == 19:
            rows[tuple(f[1:8])] = f[8:]
        elif f[0] == "X":
            sys.exit("%s: wrong result: %s" % (path, ln))
        elif f[0] == "S":
            print("not measured in %s: %s\n" % (path, ln.strip()))
        elif f[0] == "END":
            end = f[1]
    if end != "complete":
        sys.exit("%s: END is %s" % (path, end))
    return rows


def tables(paths):
    logs = [load(p) for p in paths]
    if any(list(x) != list(logs[0]) for x in logs):
        sys.exit("the logs have different rows")
    n, last = len(logs), None
    for key in logs[0]:
        g, name, var, size, p, _q, mode = key
        head = (g, name if g not in ("window",) else name, mode if g in ("copy", "set") else "")
        if head != last:
            print("\n### %s: %s%s\n" % (g, name, ""))
            print("| variant | size | %s mode | cycles / item | vs control | rounds min-max | stall | I-miss | D-miss | D-writeback / item | "
                  "A-C | runs differ |%s" % ("other data |" if g == "spr" else "", " MB/s |" if g in ("copy", "set") else ""))
            print("|---" * (12 + (g == "spr") + (g in ("copy", "set"))) + "|")
            last = head
        v = [[float(x) if x != "-" else None for x in lg[key][:10]] for lg in logs]
        m = [None if None in c else sum(c) / n for c in zip(*v)]
        num = lambda x, f: "-" if x is None else f % x                                             # noqa: E731
        b = [x[1] for x in v]
        # the CPU halts while the thread waits for the DMAC and its cycle counter stops: CPU time only, no speed
        extra = "" if g not in ("copy", "set") else " CPU time only |" if var == "dmac" else " %.1f |" % (int(size) * 333.0 / m[1])
        print("| %s | %s | %s%s | %.2f | %+.1f %% | %.2f-%.2f | %s | %s | %s | %s | %.2f %%%s | %.2f %% |%s" % (
            var, size, p + " | " if g == "spr" else "", mode, m[1], 100 * (m[1] / m[0] - 1), min(x[3] for x in v), max(x[4] for x in v),
            "-" if m[6] is None else "%.0f %%" % (100 * m[6] / m[1]), num(m[7], "%.3f"), num(m[8], "%.3f"), num(m[9], "%.3f"),
            max(abs(x[5]) for x in v), " noisy" if any(lg[key][10] for lg in logs) else "", 100 * (max(b) / min(b) - 1), extra))


def main(a):
    k = a.index("--") if "--" in a else len(a)
    print("%d run(s). Cycles at 333 MHz per item, the empty pass subtracted. D-writeback: lines." % k)
    tables(a[:k])
    if a[k + 1:]:
        print("\n## CACHE Fill\n")
        tables(a[k + 1:])


if __name__ == "__main__":
    main(sys.argv[1:])
