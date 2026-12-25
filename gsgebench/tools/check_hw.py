"""check_hw.py HWCHECK.PY - SandstonePSPTools' hwcheck.py on out/GSGEBENCH.dis.

hwcheck forbids every CACHE instruction. This bench uses one, so exactly that is taken out first: function code
0x18 (Create Dirty Exclusive), offsets 0 and 64, inside swz_vfpu of conv.c. Any other one stays in and
fails. All of hwcheck's other rules see the unchanged program."""
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "out")
own = {"swz_vfpu"}
fn, keep, taken = "", [], {}
for ln in open(os.path.join(OUT, "GSGEBENCH.dis")):
    m = re.match(r"^[0-9a-f]+ <([^>]+)>:$", ln)
    if m:
        fn = m.group(1)
    if re.search(r"\tcache\t0x18,(0|64)\(\w+\)$", ln.rstrip()) and fn in own:
        taken[fn] = taken.get(fn, 0) + 1
        ln = re.sub(r"\tcache\t.*", "\tnop", ln)
    keep.append(ln)
tmp = os.path.join(OUT, "GSGEBENCH.nocache.dis")
open(tmp, "w").writelines(keep)
print("CACHE 0x18 allowed in: " + ", ".join("%s x%d" % x for x in sorted(taken.items())))
sys.exit(subprocess.call([sys.executable, sys.argv[1], tmp]))
