"""vuprog.py - the guest functions, the micro program and the input data of VUBENCH. Synthetic."""
import random
import struct

import vu
from ee import Asm

NCL = 8
CODE, KSTEP, CSTEP = 0x00100000, 0x20000, 0x400           # as TRANSBENCH: its translate() is used
RAM, OUT, OUTEND = 0x10000, 0x8000, 0x8B00
DT = 0x3C888889


def f(o, dest, fd, fs, ft, kind=""):
    return ("vf", o, False, dest, fd, fs, ft, kind)


def fa(o, dest, fs, ft, kind=""):
    return ("vf", o, True, dest, 0, fs, ft, kind)


def matvec(A, d, s, dest="xyzw", w=None):
    """d = vf4 * s.x + vf5 * s.y + vf6 * s.z + vf7 * (w or s).w: the usual PS2 sequence"""
    A(*fa("mul", dest, 4, s, "x"))
    A(*fa("madd", dest, 5, s, "y"))
    A(*fa("madd", dest, 6, s, "z"))
    A(*f("madd", dest, d, 7, s if w is None else w, "w"))


def loadm(A, reg):
    for k in range(4):
        A("lqc2", 4 + k, 16 * k, reg)


def loop(A, n, body, sa, sb):
    A("addiu", "t0", "zero", n)
    A.L("loop")
    body()
    A("addiu", "t0", "t0", -1)
    A("addiu", "a0", "a0", sa)
    A("bne", "t0", "zero", "loop")
    A("addiu", "a1", "a1", sb)
    A("jr", "ra")
    A("addu", "v0", "a1", "zero")


def k_xform(A):
    """16 vectors x a 4x4 matrix"""
    loadm(A, "a2")

    def b():
        A("lqc2", 1, 0, "a0")
        matvec(A, 2, 1)
        A("sqc2", 2, 0, "a1")
    loop(A, 16, b, 16, 16)


def k_mmul(A):
    """4 products of 4x4 matrices"""
    def b():
        loadm(A, "a0")
        for k in range(4):
            A("lqc2", 1, 64 + 16 * k, "a0")
            matvec(A, 2, 1)
            A("sqc2", 2, 16 * k, "a1")
    loop(A, 4, b, 128, 64)


def k_light(A):
    """8 normals: 3 lights + ambient, times the vertex colour (xyz only, alpha kept)"""
    loadm(A, "a2")

    def b():
        A("lqc2", 1, 0, "a0")
        A("lqc2", 2, 16, "a0")
        matvec(A, 3, 1, "xyz", 0)
        A(*f("mul", "xyz", 2, 2, 3))
        A("sqc2", 2, 0, "a1")
    loop(A, 8, b, 32, 16)


def k_integ(A):
    """16 bodies: velocity += acceleration * dt, position += velocity * dt (I register)"""
    A("ctc2", "a2", 21)

    def b():
        A("lqc2", 1, 0, "a0")
        A("lqc2", 2, 16, "a0")
        A("lqc2", 3, 32, "a0")
        A(*f("mul", "xyz", 4, 3, 0, "i"))
        A(*f("add", "xyz", 2, 2, 4))
        A(*f("mul", "xyz", 5, 2, 0, "i"))
        A(*f("add", "xyz", 1, 1, 5))
        A("sqc2", 2, 16, "a1")
        A("sqc2", 1, 0, "a1")
    loop(A, 16, b, 48, 32)


def k_dist(A):
    """16 distances: vector difference and squares in VU0, square root in the FPU"""
    def b():
        A("lqc2", 1, 0, "a0")
        A("lqc2", 2, 16, "a0")
        A(*f("sub", "xyz", 3, 1, 2))
        A(*f("mul", "xyz", 3, 3, 3))
        A(*f("add", "x", 3, 3, 3, "y"))
        A(*f("add", "x", 3, 3, 3, "z"))
        A("qmfc2", "t1", 3)
        A("mtc1", "t1", 0)
        A("sqrt.s", 0, 0)
        A("swc1", 0, 0, "a1")
    loop(A, 16, b, 32, 4)


def k_micro(A):
    """8 calls of the micro program: transform, divide by w, length"""
    loadm(A, "a2")
    A("lqc2", 3, 0, "a0")

    def b():
        A("lqc2", 1, 0, "a0")
        A("vcallms", 16)
        A("sqc2", 3, 0, "a1")
        A("sqc2", 10, 16, "a1")
    loop(A, 8, b, 16, 32)


def k_mempty(A):
    """8 calls of an empty micro program between a load and a store"""
    def b():
        A("lqc2", 1, 0, "a0")
        A("vcallms", 0)
        A("sqc2", 1, 0, "a1")
    loop(A, 8, b, 16, 32)


# (upper, lower, E bit). The program never depends on pipeline timing: interlocked reads and WAITQ only.
MICRO = [(None, None, True), (None, None, False),
         (fa("mul", "xyzw", 4, 1, "x"), None, False), (fa("madd", "xyzw", 5, 1, "y"), None, False),
         (fa("madd", "xyzw", 6, 1, "z"), None, False), (f("madd", "xyzw", 2, 7, 1, "w"), None, False),
         (None, ("div", 0, 3, 2, 3), False), (None, ("waitq",), False),
         (f("mul", "xyz", 3, 2, 0, "q"), None, False), (f("mul", "xyz", 9, 3, 3), None, False),
         (f("add", "x", 9, 9, 9, "y"), None, False), (f("add", "x", 9, 9, 9, "z"), None, False),
         (None, ("sqrt", 0, 0, 9, 0), False), (None, ("waitq",), False),
         (f("add", "xyzw", 10, 0, 0, "q"), None, True), (None, None, False)]

# name, function, a0, a1, a2, output bytes, items per call, unit
KERNELS = [("xform", k_xform, 0x1000, 0x8000, 0x1100, 256, 16, "vector"),
           ("mmul", k_mmul, 0x1200, 0x8200, 0, 256, 4, "matrix product"),
           ("light", k_light, 0x1400, 0x8400, 0x1500, 128, 8, "vertex"),
           ("integ", k_integ, 0x1600, 0x8600, DT, 512, 16, "body"),
           ("dist", k_dist, 0x1900, 0x8900, 0, 64, 16, "distance"),
           ("micro", k_micro, 0x1000, 0x8A00, 0x1100, 256, 8, "call"),
           ("mempty", k_mempty, 0x1000, 0x8A00, 0, 240, 8, "call")]
NAMES = [k[0] for k in KERNELS]


def bits(x):
    return struct.unpack("<I", struct.pack("<f", x))[0]


def build():
    """{name: [Asm of clone 0..7]}, guest memory"""
    rnd = random.Random(20261224)
    mem = bytearray(RAM)
    put = lambda a, v: struct.pack_into("<I", mem, a, v)                                           # noqa: E731
    for a in range(0x1000, 0x2000, 4):
        put(a, bits(rnd.uniform(0.05, 2.0) * rnd.choice((-1, 1))))
    for k in range(4):                                     # xform matrix: w stays away from 0 (the micro program divides)
        put(0x110C + 16 * k, bits((0.11, 0.07, 0.13, 3.7)[k]))
    for k in range(16):
        put(0x100C + 16 * k, bits(1.0))
    for a in range(0x1410, 0x1500, 32):                    # colours 0..1
        for k in range(4):
            put(a + 4 * k, bits(rnd.uniform(0.1, 1.0)))
    # VU1 test: 64 vertices, a projection with w = z + 4, screen scale / offset
    for k in range(64):
        for i in range(3):
            put(0x2000 + 16 * k + 4 * i, bits(rnd.uniform(-1, 1)))
        put(0x200C + 16 * k, bits(1.0))
    m = [240 * 3.0, 0, 0, 0, 0, -136 * 3.0, 0, 0, 0, 0, 20000.0, 1.0, 0, 0, 30000.0, 4.0]
    for k, v in enumerate(m):
        put(0x2400 + 4 * k, bits(v))
    prog = {}
    for n, (name, fn, *_r) in enumerate(KERNELS):
        prog[name] = []
        for i in range(NCL):
            A = Asm(CODE + KSTEP * n + CSTEP * i)
            fn(A)
            assert 4 * len(A.ops) <= CSTEP
            prog[name].append(A)
    return prog, mem


def reference():
    """{name: (output bytes, dynamic count, v0)}"""
    prog, mem0 = build()
    out = {}
    for name, _fn, a0, a1, a2, nb, _n, _u in KERNELS:
        mem = bytearray(mem0)
        for _ in range(2):
            A = prog[name][0]
            c = vu.CPU({A.base + 4 * k: (op, A.lab) for k, op in enumerate(A.ops)}, mem, MICRO)
            for r, v in (("a0", a0), ("a1", a1), ("a2", a2)):
                c.w(r, v)
            c.run(A.base)
        assert mem[:OUT] == mem0[:OUT] and not any(mem[a1 + nb:OUTEND]) and not any(mem[OUT:a1])
        out[name] = (bytes(mem[a1:a1 + nb]), c.n, c.g("v0") & 0xFFFFFFFF)
    return out
