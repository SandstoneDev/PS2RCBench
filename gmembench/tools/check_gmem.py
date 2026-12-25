"""check_gmem.py - every case of out/GMEMBENCH.elf in the Allegrex interpreter: set-up, two passes, sum, written words.

The whole program part (cases.c, kern.c) is executed as linked, with the PSP's real windows (RAM, volatile, VRAM,
scratchpad, their uncached aliases). CACHE 0x18 (Create Dirty Exclusive) fills the line with garbage, so a loop that does
not overwrite all of it fails. Large sets are shortened (the same code, fewer items); the PSP checks the full sizes in
every measurement. The DMAC cases need system calls and are left to the PSP. Writes out/host_counts.csv."""
import os
import struct
import sys
from multiprocessing import Pool

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "out")
sys.path[:0] = [os.path.join(HERE, "..", "..", "vubench", "tools"), os.path.join(HERE, "..", "..", "transbench", "tools")]
import check_elf as X  # noqa: E402
import check_vu as V  # noqa: E402
X.LIMIT = 40000000
EMPTY, CHASE, READ, WRITE, UPDATE, SPR, OBJ, CONF, UNAL, LAT, AHEAD, SEQF, WRCDE, COPY, SET = range(15)


class Cpu(V.Cpu):
    def __init__(self, mem):
        super().__init__(mem)
        self.w = [(X.BASE, mem), (0x08400000, bytearray(0x100000)), (0x04100000, bytearray(0x100000)), (0x10000, bytearray(0x4000))]
        self.count = {}

    def at(self, a, n, what):
        c = a & 0xBFFFFFFF
        for base, m in self.w:
            if base <= c <= base + len(m) - n:
                assert a % n == 0, "%s %x/%d" % (what, a, n)
                assert base == X.BASE or a & 0x3FFFFFFF >= 0x10000
                return m, c - base
        raise AssertionError("%s outside memory %x/%d" % (what, a, n))

    def rd(self, a, n):
        m, o = self.at(a, n, "load")
        return int.from_bytes(m[o:o + n], "little")

    def wr(self, a, n, v):
        m, o = self.at(a, n, "store")
        m[o:o + n] = (v & ((1 << 8 * n) - 1)).to_bytes(n, "little")

    def step(self, w, pc):
        if w >> 26 == 47:                                  # cache
            fn, o = w >> 16 & 31, w & 0xFFFF
            a = self.r[w >> 21 & 31] + (o - 0x10000 if o & 0x8000 else o) & 0xFFFFFFFF
            assert fn in (0x18, 0x1E) and not a >> 30, "cache %x %x" % (fn, a)
            m, o = self.at(a & ~63, 4, "cache")
            if fn == 0x18:
                m[o:o + 64] = b"\xEE" * 64
            self.count[fn] = self.count.get(fn, 0) + 1
            return None
        return super().step(w, pc)


def text(m, a):
    a -= X.BASE
    return m[a:m.index(0, a)].decode()


def symbols():
    return {p[-1]: int(p[0], 16) for p in (ln.split() for ln in open(os.path.join(OUT, "GMEMBENCH.sym")))}


def table():
    mem, sym = X.load(os.path.join(OUT, "GMEMBENCH.elf")), symbols()
    c = Cpu(mem)
    c.r[29] = 0x09F00000
    c.call(sym["gm_build"])
    n, late = c.rd(sym["gm_count"], 4), c.rd(sym["gm_late"], 4)
    t = []
    for i in range(n):
        t.append(struct.unpack_from("<3I4B2H4I", mem, sym["gm_case"] - X.BASE + 36 * i))
    return mem, sym, t, late, [tuple(text(mem, e[k]) for k in range(3)) for e in t]


def work(job):
    k, n = job
    mem0, sym, t, _late, names = table()
    out = []
    for i in range(k, len(t), n):
        g, nm, v, kern, mem, cold, sub, ctl, reps, size, p, q, items = t[i]
        if kern in (COPY,) and sub == 4:
            out.append((i, 0, "skipped (DMAC)"))
            continue
        e = [g, nm, v, kern, mem, cold, sub, ctl, reps, size, p, q, items]
        cut = 16384
        if kern in (CHASE, READ, WRITE, UPDATE, SEQF, WRCDE) and size > cut:
            e[12], e[9] = items * cut // size, cut
        if kern in (COPY, SET):
            e[10] = e[12] = min(p, 2)
            if size > cut:
                e[9] = cut
        c = Cpu(bytearray(mem0))
        a = sym["gm_case"] + 36 * i
        c.m[a - X.BASE:a - X.BASE + 36] = struct.pack("<3I4B2H4I", *e)
        try:
            c.r[29] = 0x09F00000
            want = c.call(sym["gm_setup"], a)
            saved = c.r[16:24] + c.r[28:31]
            c.r[29] = 0x09F00000
            got = c.call(sym["gm_run"], a, 1)
            one = c.n
            got2 = c.call(sym["gm_run"], a, 2)
            assert c.r[16:24] + c.r[28:30] == saved[:-1], "callee-saved registers"
            bad = c.call(sym["gm_verify"], a)
            assert got == got2 == want and not bad, "sums %08x %08x want %08x, wrong words %d" % (got, got2, want, bad)
            if kern == LAT and names[i][2] == "fill first" or kern in (AHEAD, SEQF) and names[i][2] != "none":
                assert c.count.get(0x1E), "no Fill executed"
            out.append((i, one / e[12], ""))
        except (AssertionError, ValueError, KeyError) as x:
            out.append((i, 0, "BAD " + repr(x)))
    return out


def main():
    _m, _s, t, late, names = table()
    n = 6
    with Pool(n) as pool:
        res = sorted(r for part in pool.map(work, [(k, n) for k in range(n)]) for r in part)
    rows, bad, skipped = ["group,name,variant,size,mode,instructions_per_item"], 0, 0
    for i, per, why in res:
        if why.startswith("BAD"):
            bad += 1
            print(names[i], t[i][9:], why)
        skipped += why.startswith("skipped")
        assert t[i][7] < len(t) and names[t[i][7]][0] == names[i][0], "control of %d" % i
        assert (t[i][7] >= late) == (i >= late)
        rows.append("%s,%s,%s,%d,%s,%s" % (names[i] + (t[i][9], "cold" if t[i][5] else "hot", "%.2f" % per if per else "-")))
    open(os.path.join(OUT, "host_counts.csv"), "w", newline="\n").write("\n".join(rows) + "\n")
    print("%d cases (%d last), %d skipped, %d bad" % (len(t), len(t) - late, skipped, bad))
    return bad


if __name__ == "__main__":
    sys.exit(1 if main() else 0)
