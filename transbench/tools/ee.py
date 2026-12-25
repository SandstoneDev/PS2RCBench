"""ee.py - a tiny R5900 (PS2 EE) assembler and interpreter for the synthetic TRANSBENCH program.

Written for this benchmark: no code or data of any game. The interpreter is independent of PS2RC, so its results
(return value, output memory, executed guest instructions) are the reference every translated variant is checked
against. FPU model: PS2RC's (PCSX2 eeClampMode 2): inputs with exponent 0 -> +-0, exponent 255 -> +-FMAX, IEEE single,
round toward zero, denormal results -> +-0, overflow -> +-FMAX.
"""
import struct
from fractions import Fraction

REG = {n: i for i, n in enumerate(
    "zero at v0 v1 a0 a1 a2 a3 t0 t1 t2 t3 t4 t5 t6 t7 s0 s1 s2 s3 s4 s5 s6 s7 t8 t9 k0 k1 gp sp fp ra".split())}
M64 = (1 << 64) - 1
FMAX = 0x7F7FFFFF

# mnemonic: (format, encoding data)
R3 = {"addu": 0x21, "subu": 0x23, "and": 0x24, "or": 0x25, "xor": 0x26, "nor": 0x27, "slt": 0x2A, "sltu": 0x2B,
      "daddu": 0x2D, "dsubu": 0x2F}
SHIFT = {"sll": 0x00, "srl": 0x02, "sra": 0x03, "dsll": 0x38, "dsrl": 0x3A, "dsra": 0x3B, "dsll32": 0x3C,
         "dsrl32": 0x3E, "dsra32": 0x3F}
SHIFTV = {"sllv": 0x04, "srlv": 0x06, "srav": 0x07}
IMM = {"addiu": 0x09, "slti": 0x0A, "sltiu": 0x0B, "andi": 0x0C, "ori": 0x0D, "xori": 0x0E, "daddiu": 0x19}
MEM = {"lb": 0x20, "lh": 0x21, "lwl": 0x22, "lw": 0x23, "lbu": 0x24, "lhu": 0x25, "lwr": 0x26, "ld": 0x37,
       "ldl": 0x1A, "ldr": 0x1B, "lq": 0x1E, "sb": 0x28, "sh": 0x29, "swl": 0x2A, "sw": 0x2B, "swr": 0x2E,
       "sd": 0x3F, "sdl": 0x2C, "sdr": 0x2D, "sq": 0x1F}
FMEM = {"lwc1": 0x31, "swc1": 0x39}
MMI = {"paddw": (0x08, 0x00), "psubw": (0x08, 0x01), "pcgtw": (0x08, 0x02), "pmaxw": (0x08, 0x03),
       "pextlw": (0x08, 0x12), "pcpyld": (0x09, 0x0E), "pand": (0x09, 0x12), "pxor": (0x09, 0x13),
       "por": (0x29, 0x12)}
FP3 = {"add.s": 0x00, "sub.s": 0x01, "mul.s": 0x02, "div.s": 0x03, "madd.s": 0x1C, "max.s": 0x28, "min.s": 0x29}
FPA = {"mula.s": 0x1A, "madda.s": 0x1E}
FCMP = {"c.lt.s": 0x34, "c.le.s": 0x36}
BR2 = {"beq": 0x04, "bne": 0x05, "beql": 0x14, "bnel": 0x15}
BRZ = {"blez": 0x06, "bgtz": 0x07}
BC1 = {"bc1f": 0, "bc1t": 1}


class Asm:
    """Instructions as tuples (mnemonic, operands...); labels are strings, resolved in words()."""
    def __init__(self, base):
        self.base, self.ops, self.lab = base, [], {}

    def L(self, name):
        self.lab[name] = self.base + 4 * len(self.ops)

    def __call__(self, m, *a):
        self.ops.append((m,) + a)


def _r(x):
    return x if isinstance(x, int) else REG[x]


def encode(op, pc, lab):
    m, a = op[0], op[1:]
    t = lambda x: lab[x] if isinstance(x, str) else x                                              # noqa: E731
    if m == "nop":
        return 0
    if m in R3:
        return _r(a[1]) << 21 | _r(a[2]) << 16 | _r(a[0]) << 11 | R3[m]
    if m in SHIFT:
        return _r(a[1]) << 16 | _r(a[0]) << 11 | a[2] << 6 | SHIFT[m]
    if m in SHIFTV:
        return _r(a[2]) << 21 | _r(a[1]) << 16 | _r(a[0]) << 11 | SHIFTV[m]
    if m in IMM:
        return IMM[m] << 26 | _r(a[1]) << 21 | _r(a[0]) << 16 | (a[2] & 0xFFFF)
    if m == "lui":
        return 0x0F << 26 | _r(a[0]) << 16 | (a[1] & 0xFFFF)
    if m in MEM:
        return MEM[m] << 26 | _r(a[2]) << 21 | _r(a[0]) << 16 | (a[1] & 0xFFFF)
    if m in FMEM:
        return FMEM[m] << 26 | _r(a[2]) << 21 | a[0] << 16 | (a[1] & 0xFFFF)
    if m in MMI:
        fn, sub = MMI[m]
        return 0x1C << 26 | _r(a[1]) << 21 | _r(a[2]) << 16 | _r(a[0]) << 11 | sub << 6 | fn
    if m == "psllw":
        return 0x1C << 26 | _r(a[1]) << 16 | _r(a[0]) << 11 | a[2] << 6 | 0x3C
    if m in FP3:
        return 0x11 << 26 | 0x10 << 21 | a[2] << 16 | a[1] << 11 | a[0] << 6 | FP3[m]
    if m == "sqrt.s":
        return 0x11 << 26 | 0x10 << 21 | a[1] << 16 | a[0] << 6 | 0x04
    if m in FPA:
        return 0x11 << 26 | 0x10 << 21 | a[1] << 16 | a[0] << 11 | FPA[m]
    if m in FCMP:
        return 0x11 << 26 | 0x10 << 21 | a[1] << 16 | a[0] << 11 | FCMP[m]
    if m == "mtc1":
        return 0x11 << 26 | 0x04 << 21 | _r(a[0]) << 16 | a[1] << 11
    if m == "mfc1":
        return 0x11 << 26 | _r(a[0]) << 16 | a[1] << 11
    if m == "mult":                                       # three-operand R5900 form with rd = 0
        return _r(a[0]) << 21 | _r(a[1]) << 16 | 0x18
    if m == "divu":
        return _r(a[0]) << 21 | _r(a[1]) << 16 | 0x1B
    if m in ("mflo", "mfhi"):
        return _r(a[0]) << 11 | (0x12 if m == "mflo" else 0x10)
    off = lambda x: ((t(x) - pc - 4) >> 2) & 0xFFFF                                                # noqa: E731
    if m in BR2:
        return BR2[m] << 26 | _r(a[0]) << 21 | _r(a[1]) << 16 | off(a[2])
    if m in BRZ:
        return BRZ[m] << 26 | _r(a[0]) << 21 | off(a[1])
    if m in BC1:
        return 0x11 << 26 | 0x08 << 21 | BC1[m] << 16 | off(a[0])
    if m == "jal":
        return 0x03 << 26 | (t(a[0]) >> 2) & 0x3FFFFFF
    if m == "jr":
        return _r(a[0]) << 21 | 0x08
    if m == "jalr":
        return _r(a[0]) << 21 | 31 << 11 | 0x09
    raise ValueError(op)


# ---------------------------------------------------------------- FPU
def f_in(x):
    e = x & 0x7F800000
    return x & 0x80000000 if e == 0 else (x & 0x80000000) | FMAX if e == 0x7F800000 else x


def frac(x):
    return Fraction(struct.unpack("<f", struct.pack("<I", f_in(x)))[0])


def rz(v, neg_zero=False):
    """Fraction -> single bits, round toward zero, denormal -> 0, overflow -> FMAX."""
    if v == 0:
        return 0x80000000 if neg_zero else 0
    s, v, e = (0x80000000 if v < 0 else 0), abs(v), 0
    e = v.numerator.bit_length() - v.denominator.bit_length()
    if v < Fraction(2) ** e:
        e -= 1
    if e < -126:
        return s
    if e > 127:
        return s | FMAX
    man = int(v / Fraction(2) ** (e - 23))
    return s | (e + 127) << 23 | (man - (1 << 23))


def fadd(a, b):
    a, b = f_in(a), f_in(b)
    v = frac(a) + frac(b)
    return rz(v, v == 0 and a >> 31 == 1 and b >> 31 == 1)


def fmul(a, b):
    v = frac(a) * frac(b)
    r = rz(v, bool((a ^ b) >> 31))
    return r


def fsqrt(a):
    if a & 0x7F800000 == 0:
        return a & 0x80000000
    import math
    v = frac(a & 0x7FFFFFFF)
    k = 60                                                # floor(sqrt(v * 4^k)) / 2^k: exact truncation for our inputs
    return rz(Fraction(math.isqrt(int(v * 4 ** k)), 2 ** k))


def neg(a):
    return a ^ 0x80000000


# ---------------------------------------------------------------- interpreter
def sx32(v):
    v &= 0xFFFFFFFF
    return (v | ~0xFFFFFFFF) & M64 if v >> 31 else v


def s64(v):
    return v - (1 << 64) if v >> 63 else v


def s32(v):
    v &= 0xFFFFFFFF
    return v - (1 << 32) if v >> 31 else v


class CPU:
    def __init__(self, code, mem):
        self.code, self.mem = code, mem                   # {address: (op, labels)}, bytearray at guest 0
        self.r, self.f, self.acc, self.c = [0] * 32, [0] * 32, 0, 0   # r: 128-bit ints
        self.lo = self.hi = 0
        self.n = 0
        self.hist = {}
        self.touched = set()                              # static guest instructions executed at least once

    def g(self, n):
        return self.r[_r(n)] & M64

    def w(self, n, v):
        n = _r(n)
        if n:
            self.r[n] = (self.r[n] & ~M64) | (v & M64)

    def q(self, n, v):
        n = _r(n)
        if n:
            self.r[n] = v & ((1 << 128) - 1)

    def rd(self, a, n):
        a &= 0xFFFFFFFF
        assert a + n <= len(self.mem) and a % n == 0, "load %x/%d" % (a, n)
        return int.from_bytes(self.mem[a:a + n], "little")

    def wr(self, a, n, v):
        a &= 0xFFFFFFFF
        assert a + n <= len(self.mem) and a % n == 0, "store %x/%d" % (a, n)
        self.mem[a:a + n] = (v & ((1 << 8 * n) - 1)).to_bytes(n, "little")

    def run(self, pc, stop=0xDEAD0000):
        self.w("ra", stop)
        npc = pc + 4
        while pc & 0xFFFFFFFF != stop:
            op, lab = self.code[pc]
            nn, skip = self.step(op, pc, lab, npc)
            pc, npc = npc, nn
            if skip:                                       # branch-likely not taken: the delay slot is annulled
                pc, npc = npc, npc + 4
        return self

    def step(self, op, pc, lab, npc):
        m, a = op[0], op[1:]
        self.n += 1
        self.hist[m] = self.hist.get(m, 0) + 1
        self.touched.add(pc)
        g, w = self.g, self.w
        t = lambda x: lab[x] if isinstance(x, str) else x                                          # noqa: E731
        nxt = npc + 4
        if m == "nop":
            pass
        elif m in R3:
            x, y = g(a[1]), g(a[2])
            w(a[0], {"addu": lambda: sx32(x + y), "subu": lambda: sx32(x - y), "and": lambda: x & y,
                     "or": lambda: x | y, "xor": lambda: x ^ y, "nor": lambda: ~(x | y),
                     "slt": lambda: int(s64(x) < s64(y)), "sltu": lambda: int(x < y),
                     "daddu": lambda: x + y, "dsubu": lambda: x - y}[m]())
        elif m in SHIFT:
            x, s = g(a[1]), a[2]
            lo = x & 0xFFFFFFFF
            w(a[0], {"sll": lambda: sx32(lo << s), "srl": lambda: sx32(lo >> s), "sra": lambda: sx32(s32(lo) >> s),
                     "dsll": lambda: x << s, "dsrl": lambda: x >> s, "dsra": lambda: s64(x) >> s,
                     "dsll32": lambda: x << (s + 32), "dsrl32": lambda: x >> (s + 32),
                     "dsra32": lambda: s64(x) >> (s + 32)}[m]())
        elif m in SHIFTV:
            lo, s = g(a[1]) & 0xFFFFFFFF, g(a[2]) & 31
            w(a[0], sx32(lo << s) if m == "sllv" else sx32(lo >> s) if m == "srlv" else sx32(s32(lo) >> s))
        elif m in IMM:
            x, i = g(a[1]), a[2]
            w(a[0], {"addiu": lambda: sx32(x + i), "daddiu": lambda: x + i, "slti": lambda: int(s64(x) < i),
                     "sltiu": lambda: int(x < i & M64), "andi": lambda: x & i & 0xFFFF, "ori": lambda: x | i & 0xFFFF,
                     "xori": lambda: x ^ i & 0xFFFF}[m]())
        elif m == "lui":
            w(a[0], sx32(a[1] << 16))
        elif m in MEM:
            self.memop(m, a[0], (g(a[2]) + a[1]) & 0xFFFFFFFF)
        elif m == "lwc1":
            self.f[a[0]] = self.rd(g(a[2]) + a[1], 4)
        elif m == "swc1":
            self.wr(g(a[2]) + a[1], 4, self.f[a[0]])
        elif m in MMI or m == "psllw":
            x = [self.r[_r(a[1])] >> 32 * k & 0xFFFFFFFF for k in range(4)]
            y = [self.r[_r(a[2])] >> 32 * k & 0xFFFFFFFF for k in range(4)] if m != "psllw" else None
            z = {"paddw": lambda: [p + q for p, q in zip(x, y)], "psubw": lambda: [p - q for p, q in zip(x, y)],
                 "pcgtw": lambda: [0xFFFFFFFF * (s32(p) > s32(q)) for p, q in zip(x, y)],
                 "pmaxw": lambda: [max(s32(p), s32(q)) for p, q in zip(x, y)],
                 "pextlw": lambda: [y[0], x[0], y[1], x[1]], "pcpyld": lambda: [y[0], y[1], x[0], x[1]],
                 "pand": lambda: [p & q for p, q in zip(x, y)], "por": lambda: [p | q for p, q in zip(x, y)],
                 "pxor": lambda: [p ^ q for p, q in zip(x, y)], "psllw": lambda: [p << a[2] for p in x]}[m]()
            self.q(a[0], sum((v & 0xFFFFFFFF) << 32 * k for k, v in enumerate(z)))
        elif m in FP3:
            x, y = self.f[a[1]], self.f[a[2]]
            if m == "div.s":
                r = (x ^ y) & 0x80000000 | FMAX if y & 0x7F800000 == 0 else rz(frac(x) / frac(y), bool((x ^ y) >> 31))
            elif m == "madd.s":
                r = fadd(self.acc, fmul(x, y))
            elif m in ("max.s", "min.s"):
                p, q = s32(x), s32(y)
                hi = (min if p < 0 and q < 0 else max)(p, q)
                r = (hi if m == "max.s" else p + q - hi) & 0xFFFFFFFF
            else:
                r = fadd(x, y) if m == "add.s" else fadd(x, neg(y)) if m == "sub.s" else fmul(x, y)
            self.f[a[0]] = r
        elif m == "sqrt.s":
            self.f[a[0]] = fsqrt(self.f[a[1]])
        elif m == "mula.s":
            self.acc = fmul(self.f[a[0]], self.f[a[1]])
        elif m == "madda.s":
            self.acc = fadd(self.acc, fmul(self.f[a[0]], self.f[a[1]]))
        elif m in FCMP:
            x, y = frac(self.f[a[0]]), frac(self.f[a[1]])
            self.c = int(x < y if m == "c.lt.s" else x <= y)
        elif m == "mtc1":
            self.f[a[1]] = g(a[0]) & 0xFFFFFFFF
        elif m == "mfc1":
            w(a[0], sx32(self.f[a[1]]))
        elif m == "mult":
            p = (s32(g(a[0])) * s32(g(a[1]))) & M64
            self.lo, self.hi = sx32(p), sx32(p >> 32)
        elif m == "divu":
            x, y = g(a[0]) & 0xFFFFFFFF, g(a[1]) & 0xFFFFFFFF
            self.lo, self.hi = sx32(x // y), sx32(x % y)
        elif m in ("mflo", "mfhi"):
            w(a[0], self.lo if m == "mflo" else self.hi)
        elif m in BR2:
            take = (g(a[0]) == g(a[1])) == (m in ("beq", "beql"))
            if take:
                nxt = t(a[2])
            elif m[-1] == "l":
                return npc + 4, True
        elif m in BRZ:
            v = s64(g(a[0]))
            if v <= 0 if m == "blez" else v > 0:
                nxt = t(a[1])
        elif m in BC1:
            if self.c == BC1[m]:
                nxt = t(a[0])
        elif m == "jal":
            w("ra", pc + 8)
            nxt = t(a[0])
        elif m == "jalr":
            nxt = g(a[0]) & 0xFFFFFFFF
            w("ra", pc + 8)
        elif m == "jr":
            nxt = g(a[0]) & 0xFFFFFFFF
        else:
            raise ValueError(op)
        return nxt, False

    def memop(self, m, rt, a):
        size = {"b": 1, "h": 2, "w": 4, "d": 8, "q": 16}
        if m in ("ldl", "ldr", "sdl", "sdr", "lwl", "lwr", "swl", "swr"):
            n = 8 if m[1] == "d" else 4
            s, base = a % n, a - a % n
            mem = list(self.mem[base:base + n])
            reg = list((self.g(rt) & ((1 << 8 * n) - 1)).to_bytes(n, "little"))
            # left forms: the high bytes of the register <-> memory base..a; right forms: low bytes <-> a..base+n-1
            pairs = [(n - 1 - s + k, k) for k in range(s + 1)] if m[2] == "l" else [(k - s, k) for k in range(s, n)]
            for ri, mi in pairs:
                if m[0] == "l":
                    reg[ri] = mem[mi]
                else:
                    mem[mi] = reg[ri]
            if m[0] == "s":
                self.mem[base:base + n] = bytes(mem)
            else:
                v = int.from_bytes(bytes(reg), "little")
                if n == 4:
                    v = sx32(v) if m == "lwl" or s == 0 else (self.g(rt) & ~0xFFFFFFFF) | v
                self.w(rt, v)
            return
        n = size[m[1]]
        if m[0] == "s":
            self.wr(a & ~15 if n == 16 else a, n, self.r[_r(rt)] if n == 16 else self.g(rt))
        elif n == 16:
            self.q(rt, self.rd(a & ~15, 16))
        else:
            v = self.rd(a, n)
            if not m.endswith("u") and n < 8 and v >> (8 * n - 1):
                v |= M64 & ~((1 << 8 * n) - 1)
            self.w(rt, v)
