"""vu.py - VU0 instructions for the synthetic program of VUBENCH: encoder (macro mode and micro mode) and reference
interpreter on top of ../transbench/tools/ee.py. Written for this benchmark, no code of any game.

Model (as PS2RC's, which follows PCSX2): operands exponent 0 -> +-0, exponent 255 -> +-FMAX; IEEE single, round toward
zero, flush to zero; MADD rounds the product, then the sum. A real VU differs from it in some last bits.
Tuples: ("vf", op, acc, dest, fd, fs, ft, kind) with op add/sub/mul/madd, kind "" (lane-wise), "x".."w", "i", "q".
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "transbench", "tools"))
import ee  # noqa: E402

XYZW = "xyzw"
_BC = {"add": 0, "sub": 4, "madd": 8, "mul": 24}
_LANE = {"add": 40, "madd": 41, "mul": 42, "sub": 44}
_I = {"mul": 30, "add": 34, "madd": 35, "sub": 38}
_Q = {"mul": 28, "add": 32, "madd": 33, "sub": 36}
NOP_U, NOP_L, WAITQ = 0x2FF, 0x8000033C, 0x800003BF
E = 1 << 30


def mask(dest):
    return sum(8 >> XYZW.index(c) for c in dest)


def fields(op):
    """dest / ft / fs / fd / function bits: the same in macro mode and in an upper microinstruction."""
    _v, o, acc, dest, fd, fs, ft, kind = op
    code = _BC[o] + XYZW.index(kind) if kind in tuple(XYZW) else {"": _LANE, "i": _I, "q": _Q}[kind][o]
    w = mask(dest) << 21 | ft << 16 | fs << 11
    return w | (code >> 2) << 6 | 0x3C | code & 3 if acc else w | fd << 6 | code


_encode = ee.encode


def encode(op, pc, lab):
    m, a = op[0], op[1:]
    if m == "vf":
        return 0x12 << 26 | 1 << 25 | fields(op)
    if m in ("lqc2", "sqc2"):
        return (54 if m == "lqc2" else 62) << 26 | ee._r(a[2]) << 21 | a[0] << 16 | (a[1] & 0xFFFF)
    if m == "qmfc2":
        return 0x12 << 26 | 1 << 21 | ee._r(a[0]) << 16 | a[1] << 11
    if m == "ctc2":
        return 0x12 << 26 | 6 << 21 | ee._r(a[0]) << 16 | a[1] << 11
    if m == "vcallms":
        return 0x12 << 26 | 1 << 25 | (a[0] >> 3) << 6 | 56
    return _encode(op, pc, lab)


def lower(name, fs=0, fsf=0, ft=0, ftf=0):
    return 0x80000000 | ftf << 23 | fsf << 21 | ft << 16 | fs << 11 | 14 << 6 | {"div": 0x3C, "sqrt": 0x3D}[name]


class CPU(ee.CPU):
    def __init__(self, code, mem, micro=None):
        super().__init__(code, mem)
        self.vf = [[0] * 4 for _ in range(32)]
        self.vf[0] = [0, 0, 0, 0x3F800000]
        self.vacc, self.i, self.vq, self.micro = [0] * 4, 0, 0, micro

    def fmac(self, op):
        _v, o, acc, dest, fd, fs, ft, kind = op
        res = {}
        for c in dest:
            k = XYZW.index(c)
            s = self.vf[fs][k]
            t = self.i if kind == "i" else self.vq if kind == "q" else self.vf[ft][XYZW.index(kind) if kind else k]
            res[k] = (ee.fadd(s, t) if o == "add" else ee.fadd(s, ee.neg(ee.f_in(t))) if o == "sub" else ee.fmul(s, t)
                      if o == "mul" else ee.fadd(self.vacc[k], ee.fmul(s, t)))
        for k, v in res.items():
            (self.vacc if acc else self.vf[fd])[k] = v

    def step(self, op, pc, lab, npc):
        m, a = op[0], op[1:]
        if m not in ("vf", "lqc2", "sqc2", "qmfc2", "ctc2", "vcallms"):
            return super().step(op, pc, lab, npc)
        self.n += 1
        self.hist[m] = self.hist.get(m, 0) + 1
        self.touched.add(pc)
        if m == "vf":
            self.fmac(op)
        elif m in ("lqc2", "sqc2"):
            x = (self.g(a[2]) + a[1]) & 0xFFFFFFF0
            for k in range(4):
                if m == "lqc2":
                    self.vf[a[0]][k] = self.rd(x + 4 * k, 4)
                else:
                    self.wr(x + 4 * k, 4, self.vf[a[0]][k])
        elif m == "qmfc2":
            self.q(a[0], sum(v << 32 * k for k, v in enumerate(self.vf[a[1]])))
        elif m == "ctc2":
            assert a[1] == 21
            self.i = self.g(a[0]) & 0xFFFFFFFF
        else:
            self.run_micro(a[0] // 8)
        return npc + 4, False

    def run_micro(self, k):
        end = False
        while True:
            up, lo, last = self.micro[k]
            if up:
                self.fmac(up)
            if lo and lo[0] == "div":
                x, y = self.vf[lo[1]][lo[2]], self.vf[lo[3]][lo[4]]
                assert ee.frac(y) != 0
                self.vq = ee.rz(ee.frac(x) / ee.frac(y), bool((x ^ y) >> 31))
            elif lo and lo[0] == "sqrt":
                self.vq = ee.fsqrt(self.vf[lo[3]][lo[4]] & 0x7FFFFFFF)
            if end:
                return
            end, k = last, k + 1


def micro_words(prog):
    out = []
    for up, lo, last in prog:
        lw = NOP_L if not lo else WAITQ if lo[0] == "waitq" else lower(lo[0], *lo[1:])
        out += [lw, (fields(up) if up else NOP_U) | (E if last else 0)]
    return out
