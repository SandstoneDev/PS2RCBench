"""analyze.py LOG [LOG ...] - tables from icbench_NN.txt (and icbench_exec_NN.txt) of one build. The mean of the runs is
shown, with the largest difference between them. Refuses incomplete logs and logs with different cases."""
import sys


def load(path):
    rows, clones, mem, end = {}, {}, {}, []
    for ln in open(path, encoding="utf-8", errors="replace"):
        f = ln.strip().split(",")
        if f[0] == "R":
            num = [float(x) if x != "-" else None for x in f[5:18]]
            rows[tuple(f[1:5])] = num + [f[18]]
        elif f[0] == "K":
            clones[f[1], int(f[2])] = [f[3]] + [float(x) if x != "-" else None for x in f[4:8]]
        elif f[0] == "M" and f[1] != "memory":
            mem[f[1], int(f[2])] = [float(x) for x in f[3:6]] + [f[6]]
        elif f[0] == "END":
            end.append(f[1])
    return rows, clones, mem, end


def main(paths):
    main_logs, execs = [], {}
    for p in paths:
        r, k, m, e = load(p)
        if r:
            if e != ["complete"]:
                sys.exit("%s: END is %s" % (p, e))
            main_logs.append((r, k))
        for key, v in m.items():
            execs.setdefault(key, []).append(v)
    if not main_logs:
        sys.exit("no main log")
    keys = list(main_logs[0][0])
    if any(list(r) != keys or set(k) != set(main_logs[0][1]) for r, k in main_logs):
        sys.exit("the logs have different cases")
    n = len(main_logs)

    def mean(key, i):
        v = [r[key][i] for r, _k in main_logs]
        return None if None in v else sum(v) / n
    print("%d run(s). Cycles at 333 MHz. \"leaf\" is compared by cycles per call site, the rest by cycles per instruction.\n" % n)
    group, base = None, None
    # columns: 0-2 A B C, 3-4 Bmin Bmax, 5 A-C %, 6 instructions, 7 bytes, 8 touched, 9 stall, 10 imiss, 11 dmiss, 12 wb
    for key in keys:
        g, name, p, q = key
        if g != group:
            group = g
            print("\n### %s\n" % g)
            print("| case | p | q | cycles/instr | vs first of its set | bytes | touched | I-miss per 1000 instr | "
                  "stall | A-C | runs differ |")
            print("|---|---|---|---|---|---|---|---|---|---|---|")
            base = {}
        ins = mean(key, 6)
        cyc = mean(key, 1)
        # what a case is compared with: the group's natural reference has the same work
        ref = {"coldpath": p, "leaf": (p, q), "flags": p, "flags128": p, "layout": 0, "align": 0}.get(g)
        d = "-"
        if ref is not None:
            # the same work: a called leaf runs 4 more instructions a site (jal, nop, jr, nop), so cycles per site count.
            # Cases of the other groups run the same instructions, but perhaps another number of passes.
            work = cyc / ins * (16 + int(q) + (4 if name == "called" else 0) if g == "leaf" else 1)
            base.setdefault(ref, work)
            d = "%+.1f %%" % (100 * (work / base[ref] - 1))
        b = [r[key][1] for r, _k in main_logs]
        im, st = mean(key, 10), mean(key, 9)
        note = " noisy" if any(r[key][13] for r, _k in main_logs) else ""
        print("| %s | %s | %s | %.3f | %s | %d | %d | %s | %s | %.2f %%%s | %.2f %% |" % (
            name, p, q, cyc / ins, d, mean(key, 7), mean(key, 8), "-" if im is None else "%.2f" % (1000 * im / ins),
            "-" if st is None else "%.0f %%" % (100 * st / cyc), max(abs(r[key][5]) for r, _k in main_logs), note,
            100 * (max(b) / min(b) - 1)))
    print("\n### clones, hot (64 calls)\n")
    print("| cell | fastest | median | slowest | clones > 5 % above the fastest | their mean I-miss | I-miss of the rest |")
    print("|---|---|---|---|---|---|---|")
    k = main_logs[0][1]
    for cell in dict.fromkeys(c for c, _i in k):
        v = [k[x] for x in k if x[0] == cell]
        c = sorted(x[1] for x in v)
        slow = [x for x in v if x[1] > 1.05 * c[0]]
        rest = [x for x in v if x[1] <= 1.05 * c[0]]
        def avg(s):
            return "-" if not s or s[0][2] is None else "%.1f" % (sum(x[2] for x in s) / len(s))
        print("| %s | %d | %d | %d | %d of %d | %s | %s |" % (cell, c[0], c[len(c) // 2], c[-1], len(slow), len(v), avg(slow), avg(rest)))
    if execs:
        print("\n### code executed from other memories (CP0 Count)\n\n| memory | bytes | cycles/instr, I-cache emptied | cycles/instr, again | result |\n|---|---|---|---|---|")
        for (name, nb), v in execs.items():
            print("| %s | %d | %.3f | %.3f | %s |" % (name, nb, sum(x[1] / x[0] for x in v) / len(v),
                                                       sum(x[2] / x[0] for x in v) / len(v), "/".join(sorted({x[3] for x in v}))))


if __name__ == "__main__":
    main(sys.argv[1:])
