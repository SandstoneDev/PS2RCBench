"""check_elf.py - runs every cell of the linked PSP program in a small Allegrex interpreter on the PC.

    python tools/check_elf.py [out/TRANSBENCH.elf] [out/TRANSBENCH.sym]      -> out/host_counts.csv

For clones 0, 3 and 63 of every cell: the result and the guest memory are compared with the EE reference interpreter
(ee.py), and the dynamic host instruction count of a warm call is taken (the PSP has no counter for instructions
executed). Also the code bytes of one clone. No timing: cycles come from the PSP only.
"""
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import ee  # noqa: E402
import program as P  # noqa: E402

M = 0xFFFFFFFF
OUT = os.path.join(HERE, "..", "out")
ELF = sys.argv[1] if len(sys.argv) > 1 else os.path.join(OUT, "TRANSBENCH.elf")
SYM = sys.argv[2] if len(sys.argv) > 2 else os.path.join(OUT, "TRANSBENCH.sym")
BASE, SIZE = 0x08800000, 0x01800000
LIMIT = 2000000


def load(path):
    b, mem = open(path, "rb").read(), bytearray(SIZE)
    phoff, phentsize, phnum = struct.unpack_from("<I", b, 28)[0], *struct.unpack_from("<HH", b, 42)
    for k in range(phnum):
        t, off, va, _pa, fsz, _msz, _fl, _al = struct.unpack_from("<8I", b, phoff + k * phentsize)
        if t == 1:
            assert BASE <= va and va + fsz <= BASE + SIZE, "segment at %x" % va
            mem[va - BASE:va - BASE + fsz] = b[off:off + fsz]
    return mem


def s32(v):
    return v - (1 << 32) if v & 0x80000000 else v


def fval(x):
    return ee.frac(x)


class Cpu:
    def __init__(self, mem):
        self.m, self.r, self.f = mem, [0] * 32, [0] * 32
        self.hi = self.lo = self.cc = self.n = 0
        self.v = {}

    def rd(self, a, n):
        a -= BASE
        assert 0 <= a <= SIZE - n and a % n == 0, "load %x/%d" % (a + BASE, n)
        return int.from_bytes(self.m[a:a + n], "little")

    def wr(self, a, n, v):
        a -= BASE
        assert 0 <= a <= SIZE - n and a % n == 0, "store %x/%d" % (a + BASE, n)
        self.m[a:a + n] = (v & ((1 << 8 * n) - 1)).to_bytes(n, "little")

    def call(self, fn, *args):
        self.r[4:4 + len(args)] = [x & M for x in args]
        self.r[31] = 0
        pc, npc, self.n = fn, fn + 4, 0
        while pc:
            w = int.from_bytes(self.m[pc - BASE:pc - BASE + 4], "little")
            t = self.step(w, pc)
            self.n += 1
            assert self.n < LIMIT, "endless"
            if t is None:
                pc, npc = npc, npc + 4
            elif t == -1:                                  # branch-likely not taken: slot annulled
                pc, npc = npc + 4, npc + 8
            else:
                pc, npc = npc, t
            self.r[0] = 0
        return self.r[2]

    def step(self, w, pc):
        r, f = self.r, self.f
        op, rs, rt, rd, sa, fn = w >> 26, w >> 21 & 31, w >> 16 & 31, w >> 11 & 31, w >> 6 & 31, w & 63
        imm = w & 0xFFFF
        si = imm - 0x10000 if imm & 0x8000 else imm
        btgt = pc + 4 + 4 * si
        a, b = r[rs], r[rt]
        if op == 0:
            if fn == 0: r[rd] = b << sa & M
            elif fn == 2: r[rd] = b >> sa if rs == 0 else (b >> sa | b << (32 - sa)) & M
            elif fn == 3: r[rd] = s32(b) >> sa & M
            elif fn == 4: r[rd] = b << (a & 31) & M
            elif fn == 6:
                k = a & 31
                r[rd] = (b >> k | b << 32 - k) & M if sa else b >> k
            elif fn == 7: r[rd] = s32(b) >> (a & 31) & M
            elif fn == 8: return a
            elif fn == 9:
                r[rd] = pc + 8
                return a
            elif fn == 10: r[rd] = a if b == 0 else r[rd]
            elif fn == 11: r[rd] = a if b != 0 else r[rd]
            elif fn == 16: r[rd] = self.hi
            elif fn == 18: r[rd] = self.lo
            elif fn == 17: self.hi = a
            elif fn == 19: self.lo = a
            elif fn == 22: r[rd] = 32 - a.bit_length()
            elif fn in (24, 25, 28, 29, 46, 47):
                p = s32(a) * s32(b) if fn in (24, 28, 46) else a * b
                acc = self.hi << 32 | self.lo
                p = p if fn in (24, 25) else acc + p if fn in (28, 29) else acc - p
                self.lo, self.hi = p & M, p >> 32 & M
            elif fn == 26:
                x, y = s32(a), s32(b)
                q = abs(x) // abs(y) * (1 if (x < 0) == (y < 0) else -1)
                self.lo, self.hi = q & M, (x - q * y) & M
            elif fn == 27: self.lo, self.hi = a // b, a % b
            elif fn in (32, 33): r[rd] = (a + b) & M
            elif fn in (34, 35): r[rd] = (a - b) & M
            elif fn == 36: r[rd] = a & b
            elif fn == 37: r[rd] = a | b
            elif fn == 38: r[rd] = a ^ b
            elif fn == 39: r[rd] = ~(a | b) & M
            elif fn == 42: r[rd] = int(s32(a) < s32(b))
            elif fn == 43: r[rd] = int(a < b)
            elif fn == 44: r[rd] = max(s32(a), s32(b)) & M
            elif fn == 45: r[rd] = min(s32(a), s32(b)) & M
            else: raise ValueError("special %d at %x" % (fn, pc))
            return None
        if op == 1:
            take = (s32(a) >= 0) == bool(rt & 1)
            if rt & 16: r[31] = pc + 8
            assert rt & 0x0C == 0
            return btgt if take else -1 if rt & 2 else None
        if op in (2, 3):
            if op == 3: r[31] = pc + 8
            return (pc + 4) & 0xF0000000 | (w & 0x3FFFFFF) << 2
        if op in (4, 5, 6, 7, 20, 21, 22, 23):
            k = op & 3
            take = (a == b, a != b, s32(a) <= 0, s32(a) > 0)[k]
            return btgt if take else -1 if op >= 20 else None
        if op in (8, 9): r[rt] = (a + si) & M
        elif op == 10: r[rt] = int(s32(a) < si)
        elif op == 11: r[rt] = int(a < si & M)
        elif op == 12: r[rt] = a & imm
        elif op == 13: r[rt] = a | imm
        elif op == 14: r[rt] = a ^ imm
        elif op == 15: r[rt] = imm << 16
        elif op == 17: return self.cop1(w, rs, rt, rd, sa, fn, btgt)
        elif op == 28:
            raise ValueError("special2 %d at %x" % (fn, pc))
        elif op == 31:
            if fn == 0: r[rt] = a >> sa & ((1 << rd + 1) - 1)
            elif fn == 4:
                m = (1 << rd - sa + 1) - 1
                r[rt] = b & ~(m << sa) & M | (a & m) << sa
            elif fn == 32 and sa == 16: r[rd] = (b & 0xFF ^ 0x80) - 0x80 & M
            elif fn == 32 and sa == 24: r[rd] = (b & 0xFFFF ^ 0x8000) - 0x8000 & M
            elif fn == 32 and sa == 2: r[rd] = (b & 0xFF00FF) << 8 | b >> 8 & 0xFF00FF
            else: raise ValueError("special3 %x at %x" % (w, pc))
        elif op in (32, 33, 35, 36, 37):
            n = {32: 1, 33: 2, 35: 4, 36: 1, 37: 2}[op]
            v = self.rd((a + si) & M, n)
            if op < 35 and v >> 8 * n - 1: v = v - (1 << 8 * n) & M
            r[rt] = v
        elif op in (34, 38):                                # lwl, lwr
            x = (a + si) & M
            v, s = self.rd(x & ~3, 4), x & 3
            r[rt] = (b & (1 << 24 - 8 * s) - 1 | v << 24 - 8 * s & M) if op == 34 else (
                b & ~(M >> 8 * s) & M | v >> 8 * s)
        elif op in (40, 41, 43): self.wr((a + si) & M, {40: 1, 41: 2, 43: 4}[op], b)
        elif op in (42, 46):                                # swl, swr
            x = (a + si) & M
            v, s = self.rd(x & ~3, 4), x & 3
            v = (v & ~(M >> 24 - 8 * s) & M | b >> 24 - 8 * s) if op == 42 else (v & (1 << 8 * s) - 1 | b << 8 * s & M)
            self.wr(x & ~3, 4, v)
        elif op == 49: f[rt] = self.rd((a + si) & M, 4)
        elif op == 57: self.wr((a + si) & M, 4, f[rt])
        elif op in (54, 62):                                # lv.q / sv.q
            q, x = rt | (imm & 1) << 5, (a + (si & ~3)) & M
            assert imm & 2 == 0
            if op == 54: self.v[q] = self.rd(x, 16)
            else: self.wr(x, 16, self.v[q])
        else:
            raise ValueError("op %d at %x" % (op, pc))
        return None

    def cop1(self, w, rs, ft, fs, fd, fn, btgt):
        r, f = self.r, self.f
        if rs == 0: r[ft] = f[fs]
        elif rs == 4: f[fs] = r[ft]
        elif rs == 8:
            return btgt if self.cc == (ft & 1) else -1 if ft & 2 else None
        elif rs == 16:
            x, y = f[fs], f[ft]
            for v in ((x, y) if fn in (0, 1, 2, 3) or fn >= 48 else (x,)):
                assert v & 0x7F800000 != 0x7F800000, "Inf / NaN operand"
            if fn == 0: f[fd] = ee.fadd(x, y)
            elif fn == 1: f[fd] = ee.fadd(x, y ^ 0x80000000)
            elif fn == 2: f[fd] = ee.fmul(x, y)
            elif fn == 3: f[fd] = ee.rz(fval(x) / fval(y), bool((x ^ y) >> 31))
            elif fn == 4: f[fd] = ee.fsqrt(x)
            elif fn == 5: f[fd] = x & 0x7FFFFFFF
            elif fn == 6: f[fd] = x
            elif fn == 7: f[fd] = x ^ 0x80000000
            elif fn >= 48:
                p, q = fval(x), fval(y)
                self.cc = int(bool(fn & 4 and p < q or fn & 2 and p == q))
            else: raise ValueError("cop1.s %d" % fn)
        else: raise ValueError("cop1 %x" % w)
        return None


def main():
    mem0 = load(ELF)
    sym, size = {}, {}
    for ln in open(SYM):
        p = ln.split()
        if len(p) == 4:
            sym[p[3]], size[int(p[0], 16)] = int(p[0], 16), int(p[1], 16)
        elif len(p) == 3:
            sym[p[2]] = int(p[0], 16)
    prog, guest = P.build()
    cells = re.findall(r"CELL\((\w+), (\w+), (\w+), (\d+), (\d+)\)", open(os.path.join(HERE, "..", "gen", "cells.h")).read())
    want, bad = {}, 0
    for name, _fn, args in P.KERNELS:
        A = prog[name][0]
        m = bytearray(guest)
        for _ in range(2):
            c = ee.CPU({A.base + 4 * k: (op, A.lab) for k, op in enumerate(A.ops)}, m)
            for r, v in zip(("a0", "a1", "a2", "a3"), args(0)):
                c.w(r, v)
            c.w("sp", P.STACK)
            c.run(A.base)
        want[name] = (c.g("v0") & M, bytes(m[:0xE000]), c.n, 4 * len(A.ops))
    ram, ctx = sym["g_ram"], sym["g_ctx"]
    rows = ["group,variant,kernel,guest_instructions,guest_bytes,host_instructions,host_bytes"]
    for g, v, k, _n, kind in cells:
        kind = int(kind)
        tab = sym["%s_%s_%s_tab" % (v, k, k)]
        counts = []
        for clone in (0, 3, 63):
            cpu = Cpu(bytearray(mem0))
            cpu.m[ram - BASE:ram - BASE + 0x10000] = guest
            cpu.wr(ctx + 684, 4, ram)
            cpu.wr(ctx + 688, 4, 0x01FFFFFF)
            regs = b"".join(struct.pack("<4I", *[0x01010101 * r + k for k in range(4)]) for r in range(16, 24))
            cpu.m[ctx + 256 - BASE:ctx + 384 - BASE] = regs
            fn = cpu.rd(tab + 4 * clone, 4)
            a0, a1, a2, _a3 = P.KERNELS[P.NAMES.index(k)][2](clone)
            if v == "flat":
                cpu.r[29] = 0x09F00000
                cpu.call(sym["flat_ind_disp_init"])
            try:
                for _ in range(2):
                    cpu.r[29] = 0x09F00000
                    saved = cpu.r[16:24] + cpu.r[28:31]
                    if kind == 0:
                        for n, x in ((4, a0), (5, a1), (6, a2)):
                            cpu.wr(ctx + 16 * n, 8, x)
                    if kind < 2:
                        cpu.wr(ctx + 16 * 29, 8, P.STACK)
                    res = cpu.call(fn, *((ctx,) if kind == 0 else (ctx, a0, a1, a2, 0) if kind == 1 else (ram, a0, a1, a2)))
                    assert cpu.r[16:24] + cpu.r[28:31] == saved, "callee-saved registers"
                    assert cpu.m[ctx + 256 - BASE:ctx + 384 - BASE] == regs, "guest s0-s7 changed"
                    assert kind == 2 or cpu.rd(ctx + 16 * 29, 4) == P.STACK, "guest sp changed"
                    if kind == 0:
                        res = cpu.rd(ctx + 32, 4)
                ok = res == want[k][0] and cpu.m[ram - BASE:ram - BASE + 0xE000] == want[k][1]
                why = "v0 %08x, memory %s" % (res, "ok" if cpu.m[ram - BASE:ram - BASE + 0xE000] == want[k][1] else "differs")
            except (AssertionError, ValueError, KeyError, ZeroDivisionError) as e:
                ok, why = False, repr(e)
            if not ok:
                bad += 1
                print("BAD %s %s clone %d: %s" % (v, k, clone, why))
            counts.append(cpu.n)
        # code bytes of clone 0: its functions = every function between its entry and the next clone's, by name
        nm = lambda a: {x for x in sym if sym[x] == a}                                             # noqa: E731
        A = prog[k][0]
        if v == "N":
            fns = [x for x in sym if re.match(r"N_%s_\w+_0$" % k, x) and size.get(sym[x])]
        elif v in ("vcopy", "words"):
            fns = ["%s_%s_f0" % (v, k)]
        else:
            fns = [x for x in sym for a in re.findall(r"^%s_%s_(?:fn|b)_([0-9a-f]{8})$" % (v, k), x)
                   if A.base <= int(a, 16) < A.base + 4 * len(A.ops)]
        nbytes = sum(size[a] for a in {sym[x] for x in fns})
        assert nbytes, (v, k)
        counts.sort()                                     # the clones may compile slightly differently: the median counts
        if counts[2] > 1.03 * counts[0]:
            print("note: %s %s: instructions per call differ between clones: %s" % (v, k, counts))
        rows.append("%s,%s,%s,%d,%d,%d,%d" % (g, v, k, want[k][2], want[k][3], counts[1], nbytes))
    open(os.path.join(os.path.dirname(SYM), "host_counts.csv"), "w", newline="\n").write("\n".join(rows) + "\n")
    print("%d cells, %d bad runs" % (len(cells), bad))
    return bad


if __name__ == "__main__":
    sys.exit(1 if main() else 0)
