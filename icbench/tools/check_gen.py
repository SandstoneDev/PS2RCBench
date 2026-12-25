"""check_gen.py DIR - runs every generated case (host_dump) in the Allegrex interpreter: result, instructions executed,
lines touched must equal what gen.c claims. Two passes of every case; the largest ones once."""
import concurrent.futures
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "transbench", "tools"))
import check_elf as X  # noqa: E402

CODE, TABLE, DATA = 0x08C00000, 0x08810000, 0x08820000


class Cpu(X.Cpu):
    def step(self, w, pc):
        self.lines.add(pc >> 6)
        return super().step(w, pc)


def run(a):
    d, ln = a
    i, group, name, p, q, entry, fixed, per_pass, total, nbytes, touched = ln.split()
    b = open(os.path.join(d, "%03d.bin" % int(i)), "rb").read()
    mem = bytearray(0x00A00000)
    mem[TABLE - X.BASE:TABLE - X.BASE + 8192] = b[:8192]
    mem[CODE - X.BASE:CODE - X.BASE + len(b) - 8192] = b[8192:]
    X.SIZE = len(mem)
    c = Cpu(mem)
    c.lines = set()
    passes = 1 if int(per_pass) > 300000 else 2
    c.r[29] = 0x08830000
    X.LIMIT = 1 << 30
    v = c.call(int(entry), DATA, passes, TABLE)
    want = (passes * int(total) & X.M, int(fixed) + passes * int(per_pass))
    # the driver's first / last words run once per call and are not in `touched`: at most 1 line more
    ok = (v, c.n) == want and 0 <= len(c.lines) - int(touched) // 64 <= 1
    return ok, "%s %s %s %s: result %x want %x, instructions %d want %d, lines %d want %d" % (
        group, name, p, q, v, want[0], c.n, want[1], len(c.lines), int(touched) // 64)


if __name__ == "__main__":
    lines = open(os.path.join(sys.argv[1], "cases.txt")).read().splitlines()
    with concurrent.futures.ProcessPoolExecutor(8) as ex:
        res = list(ex.map(run, [(sys.argv[1], x) for x in lines]))
    for ok, t in res:
        if not ok:
            print("BAD", t)
    print("%d cases, %d bad" % (len(res), sum(not ok for ok, _t in res)))
    sys.exit(any(not ok for ok, _t in res))
