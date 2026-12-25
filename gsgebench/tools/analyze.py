"""analyze.py MAIN_LOG [MAIN_LOG ...] -- GE_LOG [GE_LOG ...] - tables from gsgebench_NN.txt and gsgebench_ge_NN.txt of one
build. Mean of the runs and the largest difference between them. Refuses incomplete logs and logs with different rows."""
import re
import sys

# Build 1's check wants no black word after adding half of the source to black. In 16 bits one word has to be black: the
# source's first two pixels are 1/31, 1/63, 1/31, and half of that is 0. One word x 5 rounds; anything else is refused.
KNOWN = re.compile(r"X,full screen,add (bilinear|from half size),(32|480),16,wrong pixels 5$")


def load(path):
    rows, end, known = {}, None, 0
    for ln in open(path, encoding="utf-8", errors="replace"):
        f = ln.strip().split(",")
        if f[0] == "R" and len(f) == 19:
            rows[tuple(f[1:8])] = f[8:]
        elif f[0] == "G" and len(f) == 14:
            rows[tuple(f[1:5])] = f[5:]
        elif KNOWN.match(ln.strip()):
            known += 1
        elif f[0] == "X":
            sys.exit("%s: wrong result: %s" % (path, ln))
        elif f[0] == "END":
            end = f[1]
    if end != "complete" and not (end == "INCOMPLETE" and known == 3):
        sys.exit("%s: END is %s" % (path, end))
    return rows


def runs(paths):
    logs = [load(p) for p in paths]
    if any(list(x) != list(logs[0]) for x in logs):
        sys.exit("the logs have different rows")
    for key in logs[0]:
        v = [[float(x) if x != "-" else None for x in lg[key][:-1]] for lg in logs]
        m = [None if None in c else sum(c) / len(c) for c in zip(*v)]
        b = [x[1] for x in v]
        yield key, m, v, 100 * (max(b) / min(b) - 1), " noisy" if any(lg[key][-1] for lg in logs) else ""


def cpu(paths):
    last = None
    for (g, name, var, w, h, strip, mode), m, v, diff, noisy in runs(paths):
        if name == "T4 linear":                            # logged in bytes, two texels each
            w = str(2 * int(w))
        head = (g, name if g != "tex" else "", w + "x" + h if g == "tex" else strip if g == "mesh" else mode)
        if head != last:
            print("\n### %s %s\n" % (g, head[2] if g == "tex" else "%s%s" % (name, ", strips of " + strip if g == "mesh" else "")))
            print("| source | variant | mode | cycles / item | us / call | vs control | rounds min-max | stall | I-miss | D-miss | D-writeback / item | A-C | runs differ |")
            print("|---" * 13 + "|")
            last = head
        items = int(w) * int(h) if g == "tex" else {"clut": 256, "mesh": 64 * 128, "frame": 128}[g]
        num = lambda x, f: "-" if x is None else f % x                                             # noqa: E731
        print("| %s | %s | %s | %.2f | %.1f | %+.1f %% | %.2f-%.2f | %s | %s | %s | %s | %.2f %%%s | %.2f %% |" % (
            name, var, mode, m[1], m[1] * items / 333, 100 * (m[1] / m[0] - 1), min(x[3] for x in v), max(x[4] for x in v),
            "-" if m[6] is None else "%.0f %%" % (100 * m[6] / m[1]), num(m[7], "%.4f"), num(m[8], "%.4f"), num(m[9], "%.4f"),
            max(abs(x[5]) for x in v), noisy, diff))


def ge(paths):
    last = None
    for (name, var, p, bits), m, v, diff, noisy in runs(paths):
        head = (name, p if name == "128 meshes" else bits)
        if head != last:
            print("\n### GE: %s, %s\n" % (name, "strips of " + p if name == "128 meshes" else bits + " bit"))
            print("| variant | %s | us / pass | vs control | rounds min-max | pixels | control's pixels | A-C | runs differ |" % (
                "pixels a column" if name == "full screen" else "vertices a strip"))
            print("|---" * 9 + "|")
            last = head
        print("| %s | %s | %.1f | %+.1f %% | %.1f-%.1f | %d | %d | %.2f %%%s | %.2f %% |" % (
            var, p, m[1], 100 * (m[1] / m[0] - 1), min(x[3] for x in v), max(x[4] for x in v), m[6], m[7], max(abs(x[5]) for x in v), noisy, diff))


def main(a):
    k = a.index("--")
    print("%d run(s). CPU: cycles at 333 MHz per item (texel, colour, vertex, mesh), the empty pass subtracted." % k)
    cpu(a[:k])
    ge(a[k + 1:])


if __name__ == "__main__":
    main(sys.argv[1:])
