"""replay_pack.py TRACE_DIR OUT.bin [--body full|sites] - trace to replay.bin: runs of blocks, orders, cache model.
Format of the trace: ../README.md. The model is a 16 KB, 2-way, 64-byte-line cache with LRU; it only orders ideas, the
numbers come from the PSP."""
import argparse
import collections
import glob
import multiprocessing
import os
import random
import struct
import sys

MAXF, MAXSEG, MAXCODE = 16384, 1000000, 12 << 20            # as in main.c


def gap(p):
    return "G", (int(p[1]) + 3) & ~3


def load(d):
    base = 0                                             # `B address`: where the first function starts
    funcs, order, padded = {}, [], 0                                # id -> (bytes, subsystem); a gap is ("G", bytes)
    for ln in open(d + "/funcs.txt"):
        p = ln.split()
        if not p or p[0].startswith("#"):
            continue
        if p[0] == "G":
            order.append(gap(p))
        elif p[0] == "B":
            base = int(p[1], 0) & 16383
        else:
            assert int(p[0]) not in funcs, "function %s twice" % p[0]
            assert int(p[1]) > 0, "function %s has no size" % p[0]
            funcs[int(p[0])] = (max(32, (int(p[1]) + 3) & ~3), p[2])
            padded += int(p[1]) < 32
            order.append(int(p[0]))
    print("%d functions below 32 bytes were made 32 bytes long" % padded)
    return funcs, order, base


def segments(path, funcs, body):
    """[(id, first block, blocks)], calls per function, first call, arcs. Blocks count from the function's start."""
    seg, count, first, arc = [], collections.Counter(), {}, collections.Counter()
    stacks, cur, odd = collections.defaultdict(list), "0", collections.Counter()
    nblk = {f: max(1, s[0] // 64) for f, s in funcs.items()}

    def run(f, a, b):                                    # bytes a..b of f, at least the block of a
        a, b = min(a // 64, nblk[f] - 1), min(b // 64, nblk[f] - 1)
        n = max(b, a) - a + 1
        while n:
            k = min(n, 64)                               # MAXRUN of main.c
            seg.append((f, a, k))
            a, n = a + k, n - k
    for no, ln in enumerate(open(path), 1):
        p = ln.split()
        if not p or p[0].startswith("#"):
            continue
        st = stacks[cur]
        if p[0] == "S":
            cur = p[1]
        elif p[0] == "O":                                # open since before the frame, at byte p[2]
            f = int(p[1])
            assert f in funcs, "%s:%d unknown function %d" % (path, no, f)
            st.append([f, int(p[2]), 0])
            count[f] += 1
            first.setdefault(f, len(first))
        elif p[0] in "CT":
            f = int(p[1])
            assert f in funcs, "%s:%d unknown function %d" % (path, no, f)
            if st:
                g = st[-1]                               # [id, position, bytes run so far]
                site = int(p[2]) if len(p) > 2 else min(g[1] + 64, funcs[g[0]][0] - 4)
                if site < g[1]:                          # a loop went back
                    odd["back"] += 1
                    g[1] = site
                run(g[0], g[1], site)
                g[2] += site - g[1]
                g[1] = site
                arc[g[0], f] += 1
                if p[0] == "T":
                    st.pop()
            st.append([f, 0, 0])
            count[f] += 1
            first.setdefault(f, len(first))
        elif p[0] == "R":
            f = int(p[1])
            if not any(x[0] == f for x in st):
                odd["return without call"] += 1
                continue
            while st[-1][0] != f:                        # longjmp or a lost return
                odd["lost return"] += 1
                st.pop()
            _, at, done = st.pop()
            size = funcs[f][0]
            if len(p) > 2:
                end = at + max(0, int(p[2]) - done - 4)
            else:
                end = size - 4 if body == "full" else at
            run(f, at, min(end, size - 4))
        else:
            sys.exit("%s:%d: %s" % (path, no, ln))
    return seg, count, first, arc, odd


def c3(ids, funcs, count, arc, limit=16384):
    """call-chain clustering: a function follows its most frequent caller while the cluster stays small"""
    best = {}
    for (a, b), n in arc.items():
        if a != b and (b not in best or (n, -a) > (best[b][0], -best[b][1])):
            best[b] = (n, a)
    cl = {f: [f] for f in ids}
    size = {f: funcs[f][0] for f in ids}
    head = {f: f for f in ids}
    for f in sorted(ids, key=lambda f: (-count[f], f)):
        if f not in best:
            continue
        a, b = head[best[f][1]], head[f]
        if a == b or size[a] + size[b] > limit:
            continue
        cl[a] += cl[b]
        size[a] += size[b]
        for x in cl.pop(b):
            head[x] = a
    heat = {h: sum(count[x] for x in v) / size[h] for h, v in cl.items()}
    return [x for h in sorted(cl, key=lambda h: (-heat[h], h)) for x in cl[h]]


def simulate(job):
    name, pos, frames, nw = job
    res = []
    for seg in frames:
        a, b, miss = [-1] * 128, [-1] * 128, 0           # most recent, least recent line of every set
        for warm in (0, 1):
            miss = 0
            for f, blk, n in seg:
                p = pos[f] + 64 * blk
                e = p + 64 * n if blk + n < nw[f][0] else pos[f] + nw[f][1]
                for ln in range(p >> 6, (e + 63) >> 6):
                    s = ln & 127
                    if a[s] != ln:
                        if b[s] != ln:
                            miss += 1
                        b[s] = a[s]
                        a[s] = ln
        res.append(miss)
    return name, res


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("dir")
    ap.add_argument("out")
    ap.add_argument("--body", choices=("full", "sites"), default="full")
    o = ap.parse_args()
    funcs, src, base = load(o.dir)
    names = sorted(glob.glob(o.dir + "/calls_*.txt"))
    assert names, "no calls_*.txt"
    fr = [segments(p, funcs, o.body) for p in names]
    seg, count, first, arc, _ = fr[0]
    # numbers for the file: functions, then every gap of every order as a function of its own
    num = {f: i for i, f in enumerate(sorted(funcs))}
    size = [funcs[f][0] for f in sorted(funcs)]
    gaps = [x for x in src if isinstance(x, tuple)]      # every order holds all of the code, gaps with the cold part
    ids = [x for x in src if not isinstance(x, tuple)]
    hot = [f for f in ids if count[f]]
    cold = [f for f in ids if not count[f]]
    sub = sorted({funcs[f][1] for f in ids}, key=lambda s: next(i for i, f in enumerate(ids) if funcs[f][1] == s))
    by_sub = [f for s in sub for f in sorted((x for x in ids if funcs[x][1] == s), key=lambda f: (-count[f], f))]
    rnd = list(src)
    random.Random(7).shuffle(rnd)
    chain = c3(hot, funcs, count, arc)
    orders = [("source", src, 0), ("source +64", src, 1), ("subsystem+calls", by_sub + gaps, 0), ("subsystem+calls +64", by_sub + gaps, 1),
              ("first call", sorted(hot, key=first.get) + cold + gaps, 0), ("random", rnd, 0), ("C3", chain + cold + gaps, 0),
              ("C3 +64", chain + cold + gaps, 1)]
    cur = o.dir + "/order_current.txt"
    if os.path.exists(cur):
        c = [gap(p) if p[0] == "G" else int(p[0]) for p in (ln.split() for ln in open(cur)) if p and p[0][0] != "#"]
        got = [x for x in c if not isinstance(x, tuple)]
        have = set(got)
        assert len(have) == len(got) and have <= set(ids), "order_current.txt: unknown or double ids"
        rest = [f for f in ids if f not in have]
        if rest:
            print("order_current.txt lacks %d functions, put at its end" % len(rest))
        orders.append(("current", c + rest, 0))
    table = []
    for name, lst, lines in orders:
        pos, at = [0] * len(size), base
        for x in lst:
            if isinstance(x, tuple):
                at += x[1]
                continue
            if lines:
                at = (at + 63) & ~63
            pos[num[x]] = at
            at += size[num[x]]
        table.append((name, pos, at))
    frames = [[(num[f], a, n) for f, a, n in x[0]] for x in fr]
    for what, n, most in (("functions", len(size), MAXF), ("runs in a frame", max(len(s) for s in frames), MAXSEG),
                          ("bytes of code", max(t[2] for t in table), MAXCODE), ("frames", len(frames), 8), ("orders", len(table), 16)):
        assert n <= most, "too many %s: %d, at most %d" % (what, n, most)
    assert all(frames), "a frame without calls"
    assert max(a for s in frames for _, a, _ in s) < 1024, "a function above 64 KB"
    nw = [(max(1, s // 64), s) for s in size]
    with multiprocessing.Pool(4) as pool:
        miss = dict(pool.map(simulate, [(n, p, frames, nw) for n, p, _ in table]))
    print("body %s, %d functions, %d KB, called in the first frame: %d functions, %d KB" % (
        o.body, len(size), sum(size) >> 10, len(hot), sum(funcs[f][0] for f in hot) >> 10))
    for p, x in zip(names, fr):
        print("%s: %d runs, %d blocks%s" % (os.path.basename(p), len(x[0]), sum(n for _, _, n in x[0]),
                                            "".join(", %s %d" % kv for kv in x[4].items())))
    print("\nmodel, misses per 1000 blocks\n%-26s%8s" % ("order", "KB") + "".join("%12s" % os.path.basename(p)[6:-4] for p in names))
    for n, _, end in table:
        print("%-26s%8d" % (n, end >> 10) + "".join("%12.1f" % (1000 * m / sum(k for _, _, k in s)) for m, s in zip(miss[n], frames)))
    os.makedirs(os.path.dirname(o.out) or ".", exist_ok=True)
    with open(o.out, "wb") as h:
        h.write(struct.pack("<4s5I", b"RPL1", len(size), len(table), len(frames), max(t[2] for t in table), o.body == "full"))
        h.write(struct.pack("<%dI" % len(size), *size))
        for n, pos, end in table:
            h.write(struct.pack("<24sI", n.encode()[:23], end) + struct.pack("<%dI" % len(pos), *pos))
        for i, (p, s) in enumerate(zip(names, frames)):
            h.write(struct.pack("<16sI", os.path.basename(p)[6:-4].encode()[:15], len(s)))
            h.write(struct.pack("<%dI" % len(table), *(miss[t[0]][i] for t in table)))
            h.write(struct.pack("<%dI" % len(s), *(f << 18 | a << 8 | n for f, a, n in s)))
    print("%s: %d KB" % (o.out, os.path.getsize(o.out) >> 10))


if __name__ == "__main__":
    main()
