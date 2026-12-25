"""check_vu.py - every cell of out/VUBENCH.elf in the Allegrex interpreter, all clones, against the reference.

FPU cells must be bit-identical. The VFPU instructions used here are modelled with correctly rounded results
(round to nearest), which is an assumption: it finds wrong operands and wrong order, not the real last bits. Writes
out/host_counts.csv (instructions per call, counted here)."""
import math
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "out")
sys.path[:0] = [HERE, os.path.join(HERE, "..", "..", "transbench", "tools")]
import check_elf as X  # noqa: E402
import vuprog as V  # noqa: E402
import vu  # noqa: E402
M = 0xFFFFFFFF


def fl(x):
    return struct.unpack("<f", struct.pack("<I", x))[0]


def bi(v):
    try:
        x = struct.unpack("<I", struct.pack("<f", v))[0]
    except OverflowError:
        return 0x7F800000 | (0x80000000 if v < 0 else 0)
    return x if x & 0x7F800000 else x & 0x80000000


class Cpu(X.Cpu):
    def __init__(self, mem):
        super().__init__(mem)
        self.vr = [0x7FC00000] * 128                       # [matrix * 16 + column * 4 + row]

    def regs(self, v, n):
        """VFPU register number -> n indices (n = 1..4)"""
        m, c = v >> 2 & 7, v & 3
        if n == 1:
            return [m * 16 + c * 4 + (v >> 5 & 3)]
        row = v >> 5 & 2 if n != 3 else v >> 6 & 1
        return [m * 16 + ((row + i & 3) * 4 + c if v >> 5 & 1 else c * 4 + (row + i & 3)) for i in range(n)]

    def mat(self, v, n):
        m, c, row, t = v >> 2 & 7, v & 3, (v >> 5 & 2 if n != 3 else v >> 6 & 1), v >> 5 & 1
        return [[m * 16 + ((row + i & 3) * 4 + (c + j & 3) if t else (c + j & 3) * 4 + (row + i & 3)) for i in range(n)]
                for j in range(n)]

    def step(self, w, pc):
        op, r, vr = w >> 26, self.r, self.vr
        if op in (54, 62, 50, 58):                         # lv.q sv.q lv.s sv.s
            n = 4 if op in (54, 62) else 1
            v = (w >> 16 & 31) | ((w & 1) if n == 4 else (w & 3)) << 5
            o = w & 0xFFFC
            a = (r[w >> 21 & 31] + (o - 0x10000 if o & 0x8000 else o)) & M
            assert a % (4 * n) == 0
            for k, i in enumerate(self.regs(v, n)):
                if op in (54, 50):
                    vr[i] = self.rd(a + 4 * k, 4)
                else:
                    self.wr(a + 4 * k, 4, vr[i])
            return None
        if op == 18:                                       # mfv / mtv
            i = self.regs(w & 127, 1)[0]
            if w >> 21 & 31 == 3: r[w >> 16 & 31] = vr[i]
            elif w >> 21 & 31 == 7: vr[i] = r[w >> 16 & 31]
            else: raise ValueError("cop2 %08x" % w)
            return None
        if op not in (24, 25, 27, 52, 60):
            return super().step(w, pc)
        n = (w >> 7 & 1) + 2 * (w >> 15 & 1) + 1
        d, s, t, sub = w & 127, w >> 8 & 127, w >> 16 & 127, w >> 23 & 7
        f = lambda k: fl(vr[k])                                                                    # noqa: E731
        if op == 60 and sub == 0:
            S, T, D = self.mat(s, n), self.mat(t, n), self.mat(d, n)
            res = [[bi(sum(f(S[b][c]) * f(T[a][c]) for c in range(n))) for b in range(n)] for a in range(n)]
            for a in range(n):
                for b in range(n):
                    vr[D[a][b]] = res[a][b]
            return None
        if op == 60 and sub in (2, 3):
            S, T, D = self.mat(s, n), self.regs(t, n), self.regs(d, n)
            assert not set(D) & (set(T) | {x for q in S for x in q}), "overlap"
            res = [bi(sum(f(S[i][k]) * f(T[k]) for k in range(n))) for i in range(n)]
        elif op == 25 and sub == 1:
            D, res = self.regs(d, 1), [bi(sum(f(a) * f(b) for a, b in zip(self.regs(s, n), self.regs(t, n))))]
        elif op == 25 and sub == 2:
            k = f(self.regs(t, 1)[0])
            D, res = self.regs(d, n), [bi(f(a) * k) for a in self.regs(s, n)]
        elif op in (24, 25):
            fn = {(24, 0): lambda a, b: a + b, (24, 1): lambda a, b: a - b, (24, 7): lambda a, b: a / b,
                  (25, 0): lambda a, b: a * b}[op, sub]
            D, res = self.regs(d, n), [bi(fn(f(a), f(b))) for a, b in zip(self.regs(s, n), self.regs(t, n))]
        elif op == 27:                                     # vmin / vmax: as sign-magnitude integers
            key = lambda x: -(x & 0x7FFFFFFF) if x >> 31 else x                                    # noqa: E731
            fn = {2: min, 3: max}[sub]
            D, res = self.regs(d, n), [fn(vr[a], vr[b], key=key) for a, b in zip(self.regs(s, n), self.regs(t, n))]
        else:
            g, u = w >> 21 & 31, w >> 16 & 31
            fn = {(0, 0): lambda x: x, (0, 2): lambda x: x ^ 0x80000000, (0, 16): lambda x: bi(1 / fl(x)),
                  (0, 22): lambda x: bi(math.sqrt(fl(x)))}.get((g, u))
            if (g, u) == (0, 7):
                D, res = self.regs(d, n), [0x3F800000] * n
            else:
                D, res = self.regs(d, n), [fn(vr[a]) for a in self.regs(s, n)]
        for i, v in zip(D, res):
            vr[i] = v
        return None


def ulp(a, b):
    o = lambda x: -(x & 0x7FFFFFFF) if x >> 31 else x                                              # noqa: E731
    return abs(o(a) - o(b))


def main():
    sym = {}
    for ln in open(os.path.join(OUT, "VUBENCH.sym")):
        p = ln.split()
        sym[p[-1]] = int(p[0], 16)
    mem0 = X.load(os.path.join(OUT, "VUBENCH.elf"))
    ref = V.reference()
    _prog, guest = V.build()
    ram, ctx = sym["g_ram"], sym["g_ctx"]
    cells = re.findall(r"CELL\((\w+), (\w+), (\w+), (\d+), (\w+), (\w+)\)", open(os.path.join(HERE, "..", "gen", "cells.h")).read())
    code = vu.micro_words(V.MICRO)
    rows, bad = ["group,variant,kernel,guest_instructions,host_instructions"], 0
    for g, v, k, _n, obj, hook in cells:
        kern = V.KERNELS[V.NAMES.index(k)]
        _name, _f, a0, a1, a2, nb, _items, _u = kern
        want = struct.unpack("<%dI" % (nb // 4), ref[k][0])
        vf, worst, same, count = v in ("vop", "vopc", "vidiom", "vfpu"), 0, 0, 0
        for clone in (0, 3, 7):
            cpu = Cpu(bytearray(mem0))
            cpu.m[ram - X.BASE:ram - X.BASE + len(guest)] = guest
            cpu.wr(ctx + 684, 4, ram)
            cpu.wr(ctx + 688, 4, 0x01FFFFFF)
            for i, x in enumerate(code):
                cpu.wr(sym["s_micro"] + 4 * i, 4, x)
            if hook != "none":
                cpu.wr(sym["rt_vu0_callms_hook"], 4, sym["hook_" + hook])
            try:
                for _ in range(2):
                    for n, x in ((4, a0), (5, a1), (6, a2)):
                        cpu.wr(ctx + 16 * n, 8, x)
                    cpu.r[29] = 0x09F00000
                    saved = cpu.r[16:24] + cpu.r[28:31]
                    cpu.call(cpu.rd(sym[obj + "_tab"] + 4 * clone, 4), ctx)
                    assert cpu.r[16:24] + cpu.r[28:31] == saved, "callee-saved registers"
                got = struct.unpack("<%dI" % (nb // 4), bytes(cpu.m[ram - X.BASE + a1:ram - X.BASE + a1 + nb]))
                rest = bytearray(cpu.m[ram - X.BASE:ram - X.BASE + len(guest)])
                rest[a1:a1 + nb] = bytes(nb)
                worst = max([worst] + [ulp(a, b) for a, b in zip(got, want)])
                same, count = sum(a == b for a, b in zip(got, want)), cpu.n
                ok = rest == guest and cpu.rd(ctx + 32, 4) == ref[k][2] and cpu.rd(sym["tb_fatal"], 4) == 0 and (
                    worst < 64 if vf else got == want)
                why = "worst %d ulp, %d of %d same" % (worst, same, len(want))
            except (AssertionError, ValueError, KeyError, ZeroDivisionError, TypeError) as e:
                ok, why = False, repr(e)
            if not ok:
                bad += 1
                print("BAD %s %s clone %d: %s" % (v, k, clone, why))
        print("%-7s %-7s guest %4d host %5d  same %3d of %3d, worst %d ulp%s" % (
            v, k, ref[k][1], count, same, len(want), worst, " (modelled)" if vf else ""))
        rows.append("%s,%s,%s,%d,%d" % (g, v, k, ref[k][1], count))
    open(os.path.join(OUT, "host_counts.csv"), "w", newline="\n").write("\n".join(rows) + "\n")
    print("%d cells, %d bad runs" % (len(cells), bad))
    return bad


if __name__ == "__main__":
    sys.exit(1 if main() else 0)
