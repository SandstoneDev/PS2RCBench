"""check_ps2rc.py - part 2 of ICBENCH in the Allegrex interpreter: the PS2RC functions of out/ICBENCH.elf are called one
after another on the same guest memory, never reset, as main.c does. Every call must return the expected v0, and the
number of instructions of a function must stay the same after its first call, which fills the dispatch cache (main.c makes
a warm-up pass), except for the few instructions of hle_backedge_slow, taken when the loop counter runs out."""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "out")
sys.path.insert(0, os.path.join(HERE, "..", "..", "transbench", "tools"))
import check_elf as X  # noqa: E402
import program as P  # noqa: E402


def main():
    sym = {}
    for ln in open(os.path.join(OUT, "ICBENCH.sym")):
        p = ln.split()
        sym[p[-1]] = int(p[0], 16)
    _prog, guest = P.build()
    cpu = X.Cpu(X.load(os.path.join(OUT, "ICBENCH.elf")))
    ram, ctx = sym["g_ram"], sym["g_ctx"]
    cpu.m[ram - X.BASE:ram - X.BASE + len(guest)] = guest
    cpu.wr(ctx + 684, 4, ram)
    cpu.wr(ctx + 688, 4, 0x01FFFFFF)
    # expected v0 from the header the PSP program uses
    import re
    hdr = open(os.path.join(HERE, "..", "..", "transbench", "gen", "expect.h")).read()
    v0 = {m[0]: int(m[1], 16) for m in re.findall(r'\{"(\w+)", 0x\w+, 0x\w+, \d+, 0x\w+, (0x\w+)u', hdr)}
    seen, first, entered, bad, calls = {}, set(), set(), 0, 0
    step = cpu.step

    def traced(w, pc):
        if pc == sym["hle_backedge_slow"]:
            entered.add(pc)
        return step(w, pc)
    cpu.step = traced

    def go(cell, k, clone, host):
        nonlocal bad, calls
        a = P.KERNELS[P.NAMES.index(k)][2](clone)
        cpu.r[29] = 0x09F00000
        cpu.wr(ctx + 16 * 29, 8, P.STACK)
        if not host:
            for n in range(3):
                cpu.wr(ctx + 16 * (4 + n), 8, a[n])
        res = cpu.call(cpu.rd(sym["%s_%s_%s_tab" % (cell, k, k)] + 4 * clone, 4), *((ctx, a[0], a[1], a[2], 0) if host else (ctx,)))
        res = res if host else cpu.rd(ctx + 32, 4)
        calls += 1
        hit = set(entered)
        entered.clear()
        slow, n0 = bool(hit), cpu.n
        if (cell, k, clone) in first:
            n0 = seen.get((cell, k, clone), cpu.n)
            if not slow:
                seen.setdefault((cell, k, clone), cpu.n)
        first.add((cell, k, clone))
        if res != v0[k] or (cpu.n != n0 and not (slow and abs(cpu.n - n0) <= 40)):
            bad += 1
            if bad < 20:
                print("BAD %s %s clone %d: v0 %08x want %08x, instructions %d, first call %d" % (cell, k, clone, res, v0[k], cpu.n, n0))
    for n, passes in ((4, 3), (64, 1), (1, 6)):
        for cell in ("L4", "Os"):
            for _ in range(passes):
                for clone in range(n):
                    for k in P.NAMES:
                        go(cell, k, clone, False)
    for cell, k in (("L4", "copy"), ("L3", "copy"), ("L2", "mmi"), ("L4", "ind"), ("L5", "ind"), ("tramp", "call")):
        for clone in range(0, 64, 9):
            for _ in range(3):
                go(cell, k, clone, cell == "L5")
    print("%d calls, %d bad" % (calls, bad))
    return bad


if __name__ == "__main__":
    sys.exit(1 if main() else 0)
