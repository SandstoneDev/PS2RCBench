"""program.py - the ten synthetic guest functions of TRANSBENCH, written for this benchmark in R5900 assembly.

Every kernel exists NCLONES times at different guest addresses (the "cold" mode walks the clones). A kernel reads its
input, writes a separate output area and can be repeated: the second call gives the same result as the first.
Guest memory (64 KB): inputs 0x1000-0x3FFF, per-clone tables 0x4000-0x4FFF, stack below 0xF000. The guest code lies
above it (0x00100000...): only the translator sees it, it is not needed at run time.
"""
import struct

from ee import Asm

NCLONES = 64
RAM = 0x10000
STACK = 0xF000
CODE = 0x00100000
KSTEP, CSTEP = 0x20000, 0x400
TAB = 0x4000                                              # clone i: handler table TAB + 64 i, switch table TAB + 64 i + 32


def k_list(A, i):
    """walk a linked list of 16 nodes, test two fields, add a third: loads, compares, short branches"""
    A("addu", "v0", "zero", "zero")
    A.L("loop")
    A("lw", "t0", 4, "a0")
    A("lhu", "t1", 8, "a0")
    A("slt", "t2", "t0", "a1")
    A("beq", "t2", "zero", "skip")
    A("andi", "t3", "t1", 1)
    A("beq", "t3", "zero", "skip")
    A("lbu", "t4", 10, "a0")
    A("addu", "v0", "v0", "t4")
    A.L("skip")
    A("lw", "a0", 0, "a0")
    A("bne", "a0", "zero", "loop")
    A("nop")
    A("jr", "ra")
    A("nop")


def k_upd(A, i):
    """update the fields of 4 structures (word / half / byte, shifts); callee-saved registers saved with SQ / SD"""
    A("addiu", "sp", "sp", -64)
    A("sq", "s0", 0, "sp")
    A("sq", "s1", 16, "sp")
    A("sq", "s2", 32, "sp")
    A("sd", "ra", 48, "sp")
    A("daddu", "s0", "a0", "zero")
    A("daddu", "s2", "a1", "zero")
    A("addiu", "s1", "zero", 4)
    A("daddu", "v0", "zero", "zero")
    A.L("loop")
    A("lw", "t0", 0, "s0")
    A("lw", "t1", 4, "s0")
    A("lh", "t2", 8, "s0")
    A("lbu", "t3", 10, "s0")
    A("addu", "t0", "t0", "s2")
    A("sra", "t1", "t1", 3)
    A("xor", "t4", "t0", "t1")
    A("sllv", "t5", "t2", "t3")
    A("sw", "t4", 16, "s0")
    A("sw", "t5", 20, "s0")
    A("srl", "t6", "t4", 16)
    A("sh", "t6", 24, "s0")
    A("sb", "t3", 26, "s0")
    A("addu", "v0", "v0", "t4")
    A("addiu", "s1", "s1", -1)
    A("bgtz", "s1", "loop")
    A("addiu", "s0", "s0", 32)
    A("lq", "s0", 0, "sp")
    A("lq", "s1", 16, "sp")
    A("lq", "s2", 32, "sp")
    A("ld", "ra", 48, "sp")
    A("jr", "ra")
    A("addiu", "sp", "sp", 64)


def k_copy(A, i):
    """copy 512 bytes with LQ / SQ, four quadwords per iteration"""
    A("addiu", "a2", "zero", 8)
    A.L("loop")
    for k in range(4):
        A("lq", "t%d" % k, 16 * k, "a0")
    A("addiu", "a2", "a2", -1)
    for k in range(4):
        A("sq", "t%d" % k, 16 * k, "a1")
    A("addiu", "a0", "a0", 64)
    A("bne", "a2", "zero", "loop")
    A("addiu", "a1", "a1", 64)
    A("jr", "ra")
    A("daddu", "v0", "a1", "zero")


def k_mmi(A, i):
    """128-bit integer SIMD: 9 MMI operations per 32 bytes, 4 iterations"""
    A("addiu", "a2", "zero", 4)
    A.L("loop")
    A("lq", "t0", 0, "a0")
    A("lq", "t1", 16, "a0")
    A("paddw", "t2", "t0", "t1")
    A("pcgtw", "t3", "t0", "t1")
    A("pand", "t2", "t2", "t3")
    A("psllw", "t4", "t1", 2)
    A("pextlw", "t5", "t4", "t2")
    A("pcpyld", "t6", "t5", "t0")
    A("pmaxw", "t7", "t6", "t1")
    A("pxor", "t2", "t2", "t0")
    A("psubw", "t7", "t7", "t4")
    A("sq", "t2", 0, "a1")
    A("sq", "t7", 16, "a1")
    A("addiu", "a2", "a2", -1)
    A("addiu", "a0", "a0", 32)
    A("bne", "a2", "zero", "loop")
    A("addiu", "a1", "a1", 32)
    A("jr", "ra")
    A("daddu", "v0", "a1", "zero")


def k_mtx(A, i):
    """4 vectors through a 4x3 matrix: LWC1, MULA / MADDA / MADD, SWC1"""
    for k in range(12):
        A("lwc1", 4 + k, 4 * k, "a0")
    A("lui", "t0", 0x3F80)
    A("mtc1", "t0", 16)
    A("addiu", "a3", "zero", 4)
    A.L("loop")
    A("lwc1", 0, 0, "a1")
    A("lwc1", 1, 4, "a1")
    A("lwc1", 2, 8, "a1")
    A("addiu", "a3", "a3", -1)
    for k in range(3):
        A("mula.s", 4 + k, 0)
        A("madda.s", 7 + k, 1)
        A("madda.s", 10 + k, 2)
        A("madd.s", 17 + k, 13 + k, 16)
    for k in range(3):
        A("swc1", 17 + k, 4 * k, "a2")
    A("addiu", "a1", "a1", 16)
    A("bne", "a3", "zero", "loop")
    A("addiu", "a2", "a2", 16)
    A("jr", "ra")
    A("daddu", "v0", "a2", "zero")


def k_fpb(A, i):
    """8 sphere tests against a point: FPU compares and branches, SQRT / DIV on the hit path"""
    A("lwc1", 12, 0, "a1")
    A("lwc1", 13, 4, "a1")
    A("lwc1", 14, 8, "a1")
    A("mtc1", "zero", 10)
    A("addiu", "a3", "zero", 8)
    A("daddu", "v0", "zero", "zero")
    A.L("loop")
    A("lwc1", 0, 0, "a0")
    A("lwc1", 1, 4, "a0")
    A("lwc1", 2, 8, "a0")
    A("lwc1", 3, 12, "a0")
    A("sub.s", 0, 0, 12)
    A("sub.s", 1, 1, 13)
    A("sub.s", 2, 2, 14)
    A("mula.s", 0, 0)
    A("madda.s", 1, 1)
    A("madd.s", 4, 2, 2)
    A("mul.s", 5, 3, 3)
    A("c.lt.s", 5, 4)
    A("bc1t", "miss")
    A("nop")
    A("sqrt.s", 6, 4)
    A("sub.s", 7, 3, 6)
    A("div.s", 8, 7, 3)
    A("add.s", 10, 10, 8)
    A("addiu", "v0", "v0", 1)
    A("swc1", 8, 0, "a2")
    A.L("miss")
    A("max.s", 9, 4, 5)
    A("swc1", 9, 4, "a2")
    A("addiu", "a3", "a3", -1)
    A("addiu", "a0", "a0", 16)
    A("bne", "a3", "zero", "loop")
    A("addiu", "a2", "a2", 8)
    A("jr", "ra")
    A("swc1", 10, 0, "a2")


def k_call(A, i):
    """a call tree: root -> 4 x mid -> 2 leaves each (12 calls), three arguments, a result"""
    A("addiu", "sp", "sp", -64)
    A("sq", "s0", 0, "sp")
    A("sq", "s1", 16, "sp")
    A("sq", "s2", 32, "sp")
    A("sd", "ra", 48, "sp")
    A("daddu", "s0", "a0", "zero")
    A("addiu", "s1", "zero", 4)
    A("daddu", "s2", "zero", "zero")
    A.L("loop")
    A("daddu", "a0", "s0", "zero")
    A("daddu", "a1", "s1", "zero")
    A("jal", "mid")
    A("daddu", "a2", "s2", "zero")
    A("addu", "s2", "s2", "v0")
    A("addiu", "s1", "s1", -1)
    A("bgtz", "s1", "loop")
    A("addiu", "s0", "s0", 16)
    A("daddu", "v0", "s2", "zero")
    A("lq", "s0", 0, "sp")
    A("lq", "s1", 16, "sp")
    A("lq", "s2", 32, "sp")
    A("ld", "ra", 48, "sp")
    A("jr", "ra")
    A("addiu", "sp", "sp", 64)
    A.L("mid")
    A("addiu", "sp", "sp", -48)
    A("sq", "s0", 0, "sp")
    A("sq", "s1", 16, "sp")
    A("sd", "ra", 32, "sp")
    A("daddu", "s0", "a0", "zero")
    A("jal", "leaf1")
    A("daddu", "s1", "a2", "zero")
    A("daddu", "a0", "s0", "zero")
    A("daddu", "a1", "v0", "zero")
    A("jal", "leaf2")
    A("daddu", "a2", "s1", "zero")
    A("lq", "s0", 0, "sp")
    A("lq", "s1", 16, "sp")
    A("ld", "ra", 32, "sp")
    A("jr", "ra")
    A("addiu", "sp", "sp", 48)
    A.L("leaf1")
    A("lw", "t0", 0, "a0")
    A("sll", "t1", "a1", 2)
    A("addu", "t0", "t0", "t1")
    A("jr", "ra")
    A("xor", "v0", "t0", "a2")
    A.L("leaf2")
    A("lw", "t0", 4, "a0")
    A("subu", "t0", "t0", "a1")
    A("sw", "t0", 8, "a0")
    A("jr", "ra")
    A("addu", "v0", "t0", "a2")


def k_ind(A, i):
    """8 indirect calls (JALR) through a table of 4 handlers"""
    A("addiu", "sp", "sp", -80)
    A("sq", "s0", 0, "sp")
    A("sq", "s1", 16, "sp")
    A("sq", "s2", 32, "sp")
    A("sq", "s3", 48, "sp")
    A("sd", "ra", 64, "sp")
    A("daddu", "s0", "a0", "zero")
    A("daddu", "s3", "a1", "zero")
    A("addiu", "s1", "zero", 8)
    A("daddu", "s2", "zero", "zero")
    A.L("loop")
    A("lw", "t0", 0, "s0")
    A("sll", "t0", "t0", 2)
    A("addu", "t0", "t0", "s3")
    A("lw", "t9", 0, "t0")
    A("daddu", "a0", "s0", "zero")
    A("jalr", "t9")
    A("daddu", "a1", "s2", "zero")
    A("daddu", "s2", "v0", "zero")
    A("addiu", "s1", "s1", -1)
    A("bgtz", "s1", "loop")
    A("addiu", "s0", "s0", 16)
    A("daddu", "v0", "s2", "zero")
    A("lq", "s0", 0, "sp")
    A("lq", "s1", 16, "sp")
    A("lq", "s2", 32, "sp")
    A("lq", "s3", 48, "sp")
    A("ld", "ra", 64, "sp")
    A("jr", "ra")
    A("addiu", "sp", "sp", 80)
    for k, m in enumerate(("addu", "xor", "subu", "or")):
        A.L("h%d" % k)
        A("lw", "t0", 4 + 4 * (k & 1), "a0")
        A(m, "v0", "a1", "t0")
        A("jr", "ra")
        A("sw", "v0", 12, "a0")


def k_sw(A, i):
    """8 passes through a switch with 4 cases (jump table)"""
    t = TAB + 64 * i + 32
    A("addiu", "a2", "zero", 8)
    A("daddu", "v0", "zero", "zero")
    A.L("loop")
    A("lw", "t0", 0, "a0")
    A("lw", "t3", 4, "a0")
    A("sltiu", "t1", "t0", 4)
    A("beq", "t1", "zero", "next")
    A("sll", "t2", "t0", 2)
    A("lui", "t1", 0)
    A("addu", "t1", "t1", "t2")
    A("lw", "t1", t, "t1")
    A("jr", "t1")
    A("nop")
    A.L("c0")
    A("beq", "zero", "zero", "next")
    A("addu", "v0", "v0", "t3")
    A.L("c1")
    A("beq", "zero", "zero", "next")
    A("xor", "v0", "v0", "t3")
    A.L("c2")
    A("sll", "t3", "t3", 1)
    A("beq", "zero", "zero", "next")
    A("subu", "v0", "v0", "t3")
    A.L("c3")
    A("nor", "v0", "v0", "t3")
    A.L("next")
    A("addiu", "a2", "a2", -1)
    A("bne", "a2", "zero", "loop")
    A("addiu", "a0", "a0", 16)
    A("jr", "ra")
    A("nop")


def k_i64(A, i):
    """64-bit integers, unaligned LDL / LDR and SDL / SDR pairs, MULT, DIVU, bit-field shifts"""
    A("addiu", "a2", "zero", 4)
    A("daddu", "v1", "zero", "zero")
    A.L("loop")
    A("ldl", "t0", 7, "a0")
    A("ldr", "t0", 0, "a0")
    A("ld", "t1", 13, "a0")
    A("daddu", "t2", "t0", "t1")
    A("dsll32", "t3", "t2", 8)
    A("dsrl32", "t3", "t3", 24)
    A("mult", "t3", "a2")
    A("mflo", "t4")
    A("addiu", "t5", "t3", 3)
    A("divu", "t4", "t5")
    A("mfhi", "t6")
    A("daddu", "v1", "v1", "t2")
    A("addu", "v1", "v1", "t6")
    A("sdl", "t2", 7, "a1")
    A("sdr", "t2", 0, "a1")
    A("addiu", "a2", "a2", -1)
    A("addiu", "a0", "a0", 24)
    A("bgtz", "a2", "loop")
    A("addiu", "a1", "a1", 16)
    A("jr", "ra")
    A("daddu", "v0", "v1", "zero")


KERNELS = [  # name, builder, arguments a0-a3 (or a function of the clone)
    ("list", k_list, lambda i: (0x1000 + 32 * 3, 60, 0, 0)),
    ("upd", k_upd, lambda i: (0x1400, 0x1234, 0, 0)),
    ("copy", k_copy, lambda i: (0x1800, 0x1A00, 0, 0)),
    ("mmi", k_mmi, lambda i: (0x1C00, 0x1D00, 0, 0)),
    ("mtx", k_mtx, lambda i: (0x2000, 0x2040, 0x2100, 0)),
    ("fpb", k_fpb, lambda i: (0x2400, 0x24C0, 0x2500, 0)),
    ("call", k_call, lambda i: (0x2800, 0, 0, 0)),
    ("ind", k_ind, lambda i: (0x2C00, TAB + 64 * i, 0, 0)),
    ("sw", k_sw, lambda i: (0x2C00, 0, 0, 0)),
    ("i64", k_i64, lambda i: (0x3003, 0x3103, 0, 0)),
]
NAMES = [k[0] for k in KERNELS]


def lcg(seed):
    while True:
        seed = (seed * 1103515245 + 12345) & 0x7FFFFFFF
        yield seed >> 8


def build():
    """{kernel: [Asm of every clone]}, initial guest memory"""
    prog, jit = {}, lcg(77)
    for k, (name, fn, _args) in enumerate(KERNELS):
        prog[name] = []
        for i in range(NCLONES):
            # irregular distances between the clones, as between real functions (the dispatcher cache hashes addresses)
            A = Asm(CODE + k * KSTEP + i * CSTEP + 4 * (next(jit) % ((CSTEP - 0x100) // 4)))
            fn(A, i)
            assert 4 * len(A.ops) <= 0x100
            prog[name].append(A)
    m, g = bytearray(RAM), lcg(20261223)
    w = lambda a, *v: struct.pack_into("<%dI" % len(v), m, a, *[x & 0xFFFFFFFF for x in v])       # noqa: E731
    f = lambda a, *v: struct.pack_into("<%df" % len(v), m, a, *v)                                 # noqa: E731
    order = [(5 * k + 3) % 16 for k in range(16)]                                      # list order: not sequential
    for p, n in enumerate(order):
        a = 0x1000 + 32 * n
        head_fix = 0x1000 + 32 * order[p + 1] if p < 15 else 0
        w(a, head_fix, next(g) % 100)
        struct.pack_into("<HB", m, a + 8, next(g) & 0xFF | 0x100 * (p & 3), next(g) & 0xFF)
    for k in range(4):
        a = 0x1400 + 32 * k
        w(a, next(g) * 77, next(g) * 1234567)
        struct.pack_into("<hB", m, a + 8, (next(g) & 0x7FFF) - 0x4000, next(g) % 13)
    for a in list(range(0x1800, 0x1A00, 4)) + list(range(0x1C00, 0x1D00, 4)):
        w(a, next(g) * 2654435761)
    for k in range(12):
        f(0x2000 + 4 * k, ((next(g) % 4000) - 2000) / 517.0)
    for k in range(4):
        f(0x2040 + 16 * k, *[((next(g) % 20000) - 10000) / 37.0 for _ in range(3)])
    f(0x24C0, 1.25, -3.5, 7.75)
    for k in range(8):                                                                  # every other sphere is hit
        r = 1.0 + (next(g) % 900) / 100.0
        d = r * (0.4 if k % 3 else 1.7)
        f(0x2400 + 16 * k, 1.25 + d * 0.6, -3.5 - d * 0.48, 7.75 + d * 0.64, r)
    for k in range(4):
        w(0x2800 + 16 * k, next(g) * 991, next(g) * 313)
    for k, t in enumerate((0, 2, 1, 3, 3, 0, 2, 1)):
        w(0x2C00 + 16 * k, t, next(g) * 419, next(g) * 7919)
    for a in range(0x3000, 0x3080, 4):
        w(a, next(g) * 2654435761)
    for i in range(NCLONES):
        w(TAB + 64 * i, *[prog["ind"][i].lab["h%d" % k] for k in range(4)])
        w(TAB + 64 * i + 32, *[prog["sw"][i].lab["c%d" % k] for k in range(4)])
    return prog, m


