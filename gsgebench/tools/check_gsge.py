"""check_gsge.py - every CPU case of out/GSGEBENCH.elf in the Allegrex interpreter: set-up, two passes, check, callee-saved
registers. CACHE 0x18 fills the line with garbage, so a loop that does not overwrite all of it fails. 256-texel textures are
shortened in height; the PSP checks the full sizes in every segment. The GE part is left to the PSP. Writes
out/host_counts.csv."""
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
EMPTY, SWZ, T8GS, T4GS, CT32, CLUT, MESH, BUILD = range(8)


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

    def cop1(self, w, rs, ft, fs, fd, fn, btgt):
        if rs == 20 and fn == 32:                          # cvt.s.w; only the set-up of the meshes has it
            v = self.f[fs]
            self.f[fd] = struct.unpack("<I", struct.pack("<f", v - (1 << 32) if v >> 31 else v))[0]
            return None
        return super().cop1(w, rs, ft, fs, fd, fn, btgt)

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
    return {p[-1]: int(p[0], 16) for p in (ln.split() for ln in open(os.path.join(OUT, "GSGEBENCH.sym")))}


def table():
    mem, sym = X.load(os.path.join(OUT, "GSGEBENCH.elf")), symbols()
    c = Cpu(mem)
    c.r[29] = 0x09F00000
    c.call(sym["gs_build_table"])
    n = c.rd(sym["gs_count"], 4)
    t = []
    for i in range(n):
        t.append(struct.unpack_from("<3I4B2H4I", mem, sym["gs_case"] - X.BASE + 36 * i))
    return mem, sym, t, [tuple(text(mem, e[k]) for k in range(3)) for e in t]


def work(job):
    k, n = job
    mem0, sym, t, names = table()
    out = []
    for i in range(k, len(t), n):
        e = list(t[i])
        kern, w = e[3], e[9]
        if kern in (SWZ, T8GS) and w == 256 or kern in (T4GS, CT32):
            h = 128 if kern in (T4GS, CT32) else 64
            e[12] = e[12] * h // e[10]
            e[10] = h
        c = Cpu(bytearray(mem0))
        a = sym["gs_case"] + 36 * i
        c.m[a - X.BASE:a - X.BASE + 36] = struct.pack("<3I4B2H4I", *e)
        struct.pack_into("<2I", c.m, sym["gs_writeback"] - X.BASE, 0x03E00008, 0)       # jr ra; nop
        try:
            c.r[29] = 0x09F00000
            c.call(sym["gs_setup"], a)
            saved = c.r[16:24] + c.r[28:31]
            c.r[29] = 0x09F00000
            c.call(sym["gs_run"], a, 1)
            one = c.n
            c.call(sym["gs_run"], a, 2)
            assert c.r[16:24] + c.r[28:30] == saved[:-1], "callee-saved registers"
            bad = c.call(sym["gs_verify"], a)
            assert not bad, "wrong %d" % bad
            if kern != EMPTY:                                # the check itself must notice one wrong byte
                b = sym["g_vtx"] + 6 if kern == BUILD else sym["g_dst"] + 5
                c.m[b - X.BASE] ^= 0x10
                assert c.call(sym["gs_verify"], a), "gs_verify is blind"
            out.append((i, one / e[12], ""))
        except (AssertionError, ValueError, KeyError) as x:
            out.append((i, 0, "BAD " + repr(x)))
    return out


def main():
    _m, _s, t, names = table()
    n = 6
    with Pool(n) as pool:
        res = sorted(r for part in pool.map(work, [(k, n) for k in range(n)]) for r in part)
    rows, bad = ["group,name,variant,w,h,strip,mode,instructions_per_item"], 0
    for i, per, why in res:
        if why:
            bad += 1
            print(names[i], t[i][9:], why)
        assert t[i][7] < len(t) and names[t[i][7]][0] == names[i][0], "control of %d" % i
        rows.append("%s,%s,%s,%d,%d,%d,%s,%.2f" % (names[i] + tuple(t[i][9:12]) + ("cold" if t[i][5] else "hot", per)))
    open(os.path.join(OUT, "host_counts.csv"), "w", newline="\n").write("\n".join(rows) + "\n")
    print("%d cases, %d bad" % (len(t), bad))
    return bad


if __name__ == "__main__":
    sys.exit(1 if main() else 0)
