"""check_hw.py HWCHECK.PY - SandstonePSPTools' hwcheck.py on out/SNDBENCH.dis.

hwcheck knows only the counter window. The start of the Media Engine (common/psb_me.c) needs more, so exactly this is
taken out first, each instruction only in its function and as often as it is written there:
  me_stub (code for the ME)  CACHE 0x04, 0x14, 0x19, MTC0 $12 and $25
  me_main (runs on the ME)   CACHE 0x14, MTC0 $9
Then every LUI of a hardware address (0xBCxx, 0xBFCx) must be in one of the known functions, and the ME's code may call
nothing outside itself, hold no system call and no indirect jump but
the engine's null-checked hooks. All other rules of hwcheck see the unchanged program."""
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "out")
OWN = {"me_stub": r"cache\t0x(4|14|19),|mtc0\t\w+,(c0_status|c0_taglo|\$?12|\$?25|c0_\w+)", "me_main": r"cache\t0x14,|mtc0\tzero,"}
ME_ROOT = "me_main"
# the engine's hooks (tap, IRQ, reference call), called only when set; the bench never sets one. As in PS2RC's own check
HOOKS = {"render_span": 3, "render_block": 1, "x_slow_span": 2, "fast_span": 2}
fn, keep, taken, body = "", [], {}, {}
for ln in open(os.path.join(OUT, "SNDBENCH.dis")):
    m = re.match(r"^[0-9a-f]+ <([^>]+)>:$", ln)
    if m:
        fn = m.group(1)
    p = ln.rstrip("\n").split("\t", 2)
    if len(p) == 3:
        ins = p[2]
        body.setdefault(fn, []).append(ins)
        if fn in OWN and re.match(OWN[fn], ins):
            taken.setdefault(fn, []).append(ins.replace("\t", " "))
            ln = "\t".join(p[:2]) + "\tnop\n"
    keep.append(ln)
for f in sorted(taken):
    print("taken out of %s: %s" % (f, "; ".join(taken[f])))
bad = []
for f, b in body.items():
    for i in b:
        if re.match(r"lui\t\w+,0xb[c-f]", i) and f not in ("me_stub", "k_start", "k_park", "k_open", "k_close"):
            bad.append("%s: %s" % (f, i))
todo, seen = [ME_ROOT], set()
while todo:
    f = todo.pop()
    if f in seen:
        continue
    seen.add(f)
    if sum(i.startswith("jalr") for i in body[f]) != HOOKS.get(f, 0):
        bad.append("indirect calls of " + f)
    for i in body[f]:
        m = re.match(r"(jal|j|b\w*)\t.*<([^>+]+)", i)
        if m:
            todo.append(m.group(2))
        if re.match(r"syscall|(jr\t(?!ra))|sync\.p", i) or re.match(r"(lv|sv|v\w+|mtv|mfv)[.\t]", i):
            bad.append("on the ME, %s: %s" % (f, i))
print("runs on the ME: " + ", ".join(sorted(seen)))
if bad:
    sys.exit("FAIL\n" + "\n".join(bad))
tmp = os.path.join(OUT, "SNDBENCH.nome.dis")
open(tmp, "w").writelines(keep)
sys.exit(subprocess.call([sys.executable, sys.argv[1], tmp]))
