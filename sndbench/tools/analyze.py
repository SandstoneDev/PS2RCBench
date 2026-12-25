"""analyze.py LOG... -- ME_LOG... - tables of SNDBENCH from the logs of one or more runs (means). Markdown to stdout.
ms = 1/30 s of sound: 1600 frames of 48 kHz at 333 MHz."""
import sys


def rows(paths, tag):
    out = {}
    for n, p in enumerate(paths):
        txt = open(p, encoding="latin-1").read().split("\n")
        assert "END,complete" in txt, "%s is not complete" % p
        for ln in txt:
            if ln.startswith("X,") or "EMULATOR" in ln:
                print("ATTENTION %s: %s" % (p, ln))
            f = ln.split(",")
            if f[0] == tag:
                out.setdefault(tuple(key(f)), []).append(f)
    for k, v in out.items():
        assert len(v) == len(paths), "%s is not in every log" % (k,)
    return out


def key(f):
    return f[1:7] if f[0] == "R" else f[1:4] if f[0] == "M" else f[1:3]


def mean(v, i):
    return sum(float(f[i]) for f in v) / len(v)


def ms(c):
    return c * 1600 / 333000


a = sys.argv[1:]
k = a.index("--") if "--" in a else len(a)
main, me = a[:k], a[k + 1:]
R = rows(main, "R")
print("| group | case | variant | voices | pitch | chunk | cycles | against control | ms | stall | I-miss | D-miss | largest error |")
print("|---|---|---|---|---|---|---|---|---|---|---|---|---|")
spread = 0
for q, v in R.items():
    b, c = mean(v, 8), (mean(v, 7) + mean(v, 9)) / 2
    x = [float(f[8]) for f in v]
    spread = max(spread, 100 * (max(x) - min(x)) / b)
    cnt = ["%.3f" % mean(v, i) if v[0][i] != "-" else "-" for i in (13, 14, 15)]
    print("| %s | %s | %s | %s | %s | %s | %.1f | %+.0f %% | %s | %s | %s |" % (
        *q, b, 100 * (b / c - 1), "-" if q[0] == "adpcm" else "%.2f" % ms(b), " | ".join(cnt), max(int(f[17]) for f in v)))
print("\nlargest difference between the runs: %.1f %%" % spread)
if me:
    B = rows(me, "B")
    print("\n| piece | how | ms for 1 MB | MB/s | main thread's share % | longest pause us | its 1 ms waits, at most us |\n|---|---|---|---|---|---|---|")
    for q, v in B.items():
        if q[0] != "-":
            print("| %s | %s | %.0f | %.2f | %.1f | %.0f | %d |" % (*q, *(mean(v, i) for i in (3, 4, 5)), max(float(f[6]) for f in v), max(int(f[7]) for f in v)))
    M = rows(me, "M")
    print("\n| voices | volumes | chunk | main CPU | ME | ME, main CPU loads memory | ME ms | a load alone | a load beside the ME | main CPU per command | ME cycles per us |\n|---|---|---|---|---|---|---|---|---|---|---|")
    for q, v in M.items():
        x = [mean(v, i) for i in range(4, 13)]
        print("| %s | %s | %s | %.1f | %.1f (%+.1f %%) | %.1f (%+.1f %%) | %.2f | %.1f | %.1f (%+.1f %%) | %.0f | %.1f |" % (
            *q, (x[0] + x[3]) / 2, x[1], 100 * (x[1] / ((x[0] + x[3]) / 2) - 1), x[2], 100 * (x[2] / x[1] - 1), ms(x[1]), x[4], x[5], 100 * (x[5] / x[4] - 1), x[6], x[8]))
