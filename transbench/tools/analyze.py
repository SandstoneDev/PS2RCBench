"""analyze.py - tables from one or more TRANSBENCH logs of the same build.

    python tools/analyze.py out/host_counts.csv LOG [LOG ...] > table.md

Refuses logs from an emulator, at another clock than 333 MHz, incomplete, or without the counter window (then cycles
only are printed, the miss columns are left out). Several logs: the median of the runs, and the largest difference.
"""
import csv
import re
import statistics as st
import sys

COLS = ("stall internal copz imiss dmiss dwb cload cstore fpu vfpu").split()


def read(path):
    t = open(path, encoding="utf-8", errors="replace").read()
    bad = [w for w in ("EMULATOR", "NOT 333", "SUSPENDED", "CLOSED DURING") if w in t]
    if bad or "END,complete" not in t:
        raise SystemExit("%s: not usable (%s)" % (path, ", ".join(bad) or "no END,complete"))
    build = re.search(r"TRANSBENCH b(\d+)", t).group(1)
    rows = {}
    for ln in t.splitlines():
        i = ln.find("R,hot,") if "R,hot," in ln else ln.find("R,cold,")
        if i >= 0:                                        # build 1: the first row of a mode follows "hot  " / "cold "
            p = ln[i:].split(",")
            f = [float(x) for x in p[5:-1]]
            rows[p[1], p[3], p[4]] = dict(zip(["A", "B", "C", "lo", "hi", "ac"] + COLS, f), noisy=p[-1] == "noisy")
    cells = int(re.search(r"^(\d+) cells", t, re.M).group(1))
    lost = 2 * cells - len(rows) - len(re.findall(r"\bX,(?:hot|cold),", t))
    if lost:
        raise SystemExit("%s: %d of %d rows missing" % (path, lost, 2 * cells))
    return build, "counter window: open" in t, rows


def main():
    host = {(r["variant"], r["kernel"]): r for r in csv.DictReader(open(sys.argv[1]))}
    logs = [read(p) for p in sys.argv[2:]]
    if len({b for b, _w, _r in logs}) != 1:
        raise SystemExit("logs of different builds")
    win = all(w for _b, w, _r in logs)
    groups = {}
    for (v, k), r in host.items():
        groups.setdefault(r["group"], []).append((v, k))
    print("Build %s, %d run(s). Cycles per guest instruction; the empty call is subtracted." % (logs[0][0], len(logs)))
    for mode in ("hot", "cold"):
        for g, cells in groups.items():
            print("\n### %s, %s\n" % (g, mode))
            print("| kernel | variant | cyc/guest | vs L4 | spread of clones | host/guest instr | bytes/guest instr | CPI |"
                  + (" I-miss/call | D-miss/call | stall |" if win else "") + " A-C | runs differ |")
            print("|---" * (13 if win else 10) + "|")
            for v, k in sorted(cells, key=lambda c: [x[1] for x in cells].index(c[1])):
                h = host[v, k]
                rs = [r[mode, v, k] for _b, _w, r in logs if (mode, v, k) in r]
                if not rs:
                    print("| %s | %s | not measured (checksum) |" % (k, v))
                    continue
                m = lambda x: st.median(r[x] for r in rs)                                          # noqa: E731
                gi, hi = int(h["guest_instructions"]), int(h["host_instructions"])
                ctl = st.median((r["A"] + r["C"]) / 2 for r in rs)
                row = [k, v, "%.2f" % (m("B") / gi), "%+.1f %%" % (100 * (m("B") / ctl - 1)),
                       "%.1f %%" % (100 * (m("hi") - m("lo")) / m("B")) if mode == "hot" else "-", "%.2f" % (hi / gi),
                       "%.1f" % (4 * int(h["host_bytes"]) / int(h["guest_bytes"])), "%.2f" % (m("B") / hi)]
                if win:
                    row += ["%.2f" % m("imiss"), "%.2f" % m("dmiss"), "%.0f %%" % (100 * m("stall") / m("B"))]
                row += ["%.2f %%%s" % (max(abs(r["ac"]) for r in rs), " noisy" if any(r["noisy"] for r in rs) else ""),
                        "%.2f %%" % (100 * (max(r["B"] for r in rs) / min(r["B"] for r in rs) - 1)) if len(rs) > 1 else "-"]
                print("| " + " | ".join(row) + " |")


main()
