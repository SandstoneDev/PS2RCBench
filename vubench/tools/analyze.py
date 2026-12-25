"""analyze.py LOG [LOG ...] - tables from vubench_NN.txt of one build. Mean of the runs, with the largest difference between
them. Refuses incomplete logs and logs with different cells."""
import sys


def load(path):
    d = {t: {} for t in "NVROAU"}
    end = None
    keys = {"N": 1, "V": 3, "R": 4, "O": 2, "A": 3, "U": 2}
    for ln in open(path, encoding="utf-8", errors="replace"):
        ln = ln.strip().lstrip(".")                        # the progress dots go to the screen only, but be safe
        f = ln.split(",")
        if f[0] in keys and len(f) > keys[f[0]]:
            d[f[0]][tuple(f[1:1 + keys[f[0]]])] = f[1 + keys[f[0]]:]
        elif f[0] == "END":
            end = f[1]
        elif f[0] == "X":
            sys.exit("%s: a cell was not measured: %s" % (path, ln))
    if end != "complete":
        sys.exit("%s: END is %s" % (path, end))
    return d


def main(paths):
    logs = [load(p) for p in paths]
    for t in "NVROAU":
        if any(list(x[t]) != list(logs[0][t]) for x in logs):
            sys.exit("the logs have different rows (%s)" % t)
    n = len(logs)
    L = logs[0]
    print("%d run(s). Cycles at 333 MHz; the empty call is subtracted.\n" % n)
    for mode in ("hot", "cold"):
        for group in ("macro", "micro"):
            print("### %s, %s\n" % (group, mode))
            print("| kernel | variant | cycles / item | vs loc | spread of clones | stall | I-miss/call | D-miss/call | "
                  "equal words | max ulp | A-C | runs differ |\n|---|---|---|---|---|---|---|---|---|---|---|---|")
            for kern in L["N"]:
                for key in [k for k in L["R"] if k[0] == mode and k[1] == group and k[3] == kern[0]]:
                    unit, items = L["N"][kern][0], int(L["N"][kern][1])
                    v = [[float(x) if x != "-" else None for x in lg["R"][key][:9]] for lg in logs]
                    m = [None if None in c else sum(c) / n for c in zip(*v)]
                    base = [float(lg["R"][(mode, group, "loc", kern[0])][1]) for lg in logs]
                    acc = L["V"][key[1:]]
                    b = [x[1] for x in v]
                    print("| %s (%s) | %s | %.1f | %+.1f %% | %s | %s | %s | %s | %s of %s | %s | %.2f %%%s | %.2f %% |" % (
                        kern[0], unit, key[2], m[1] / items, 100 * (m[1] / (sum(base) / n) - 1),
                        "-" if mode == "cold" else "%.1f %%" % (100 * (m[4] - m[3]) / m[1]),
                        "-" if m[6] is None else "%.0f %%" % (100 * m[6] / m[1]), "-" if m[7] is None else "%.2f" % m[7],
                        "-" if m[8] is None else "%.2f" % m[8], acc[0], acc[1], acc[2], max(abs(x[5]) for x in v),
                        " noisy" if any(lg["R"][key][9] for lg in logs) else "", 100 * (max(b) / min(b) - 1)))
            print()
    nop = sum(float(x["O"][("nop", "free")][0]) for x in logs) / n
    print("### single instructions\n\nThe loop around the 32 instructions (%.2f cycles: a turn of 32 nops less 32) is subtracted.\n" % (nop - 32))
    print("| instruction | form | cycles |\n|---|---|---|")
    for key, _v in L["O"].items():
        c = sum(float(x["O"][key][0]) for x in logs) / n
        print("| %s | %s | %.2f |" % (key + ((c - (nop - 32)) / int(L["O"][key][1]),)))
    print("\n### accuracy against the VU0 model\n\n| operation | operands | clamp | same bits | same value | 1 ulp | max ulp | "
          "same as FPU round-to-nearest | inf / NaN |\n|---|---|---|---|---|---|---|---|---|")
    for key, v in L["A"].items():
        if any(x["A"][key] != v for x in logs):
            print("(the runs differ in the next row)")
        t = int(v[0])
        print("| %s | %s | %s | %.1f %% | %.1f %% | %.1f %% | %s | %.1f %% | %.1f %% |" % (
            key[0], key[1], "yes" if key[2] == "1" else "no", 100 * int(v[1]) / t, 100 * int(v[2]) / t, 100 * int(v[3]) / t, v[4],
            100 * int(v[5]) / t, 100 * int(v[6]) / t))
    print("\n### VU1: 64 vertices\n\n| variant | mode | cycles / vertex | stall | I-miss | D-miss per vertex |\n|---|---|---|---|---|---|")
    for key in L["U"]:
        v = [[float(x) if x != "-" else None for x in lg["U"][key]] for lg in logs]
        m = [None if None in c else sum(c) / n for c in zip(*v)]
        print("| %s | %s | %.1f | %s | %s | %s |" % (key + (m[0],) + tuple("-" if x is None else "%.2f" % x for x in m[3:6])))


if __name__ == "__main__":
    main(sys.argv[1:])
