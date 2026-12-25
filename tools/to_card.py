"""to_card.py - copy one bench to the Memory Stick, own folder only, with retries and a hash check.

    python tools/to_card.py transbench G:        -> G:/PSP/GAME/PS2RCB_TRANSBENCH/EBOOT.PBP

Writes only EBOOT.PBP in PSP/GAME/PS2RCB_<BENCH>/; logs already there are kept. Never deletes anything.
"""
import hashlib
import os
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def md5(p):
    return hashlib.md5(open(p, "rb").read()).hexdigest()


def main():
    bench, drive = sys.argv[1], sys.argv[2].rstrip("/\\")
    src = os.path.join(ROOT, bench, "out", "EBOOT.PBP")
    game = drive + "/PSP/GAME"
    dst = "%s/PS2RCB_%s/EBOOT.PBP" % (game, bench.upper())
    want, data = md5(src), open(src, "rb").read()
    for k in range(10):
        try:
            if not os.path.isdir(game):
                raise OSError("no %s (card not connected?)" % game)
            os.makedirs(os.path.dirname(dst), exist_ok=True)
            with open(dst, "wb") as f:
                f.write(data)
                f.flush()
                os.fsync(f.fileno())
            if md5(dst) == want:
                print("OK %s %d bytes md5 %s" % (dst, len(data), want))
                print("folder:", sorted(os.listdir(os.path.dirname(dst))))
                return 0
            print("hash differs, again")
        except OSError as e:
            print("try %d: %s" % (k + 1, e))
        time.sleep(3)
    return 1


sys.exit(main())
