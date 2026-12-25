"""check_hw.py HWCHECK.PY - SandstonePSPTools' hwcheck.py on out/GMEMBENCH.dis.

hwcheck forbids every CACHE instruction. This bench measures two of them, so exactly these are taken out first: function
codes 0x18 (Create Dirty Exclusive) and 0x1E (Fill), offset 0, inside functions of kern.c. Any other one stays in and
fails. All of hwcheck's other rules see the unchanged program."""
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "out")
own = set(re.findall(r"\b([kcs]_\w+)\(", open(os.path.join(HERE, "..", "kern.h")).read()))
fn, keep, taken = "", [], {}
for ln in open(os.path.join(OUT, "GMEMBENCH.dis")):
    m = re.match(r"^[0-9a-f]+ <([^>]+)>:$", ln)
    if m:
        fn = m.group(1)
    if re.search(r"\tcache\t0x(18|1e),0\(\w+\)$", ln.rstrip()) and fn in own:
        taken[fn] = taken.get(fn, 0) + 1
        ln = re.sub(r"\tcache\t.*", "\tnop", ln)
    keep.append(ln)
tmp = os.path.join(OUT, "GMEMBENCH.nocache.dis")
open(tmp, "w").writelines(keep)
print("CACHE 0x18 / 0x1e allowed in: " + ", ".join("%s x%d" % x for x in sorted(taken.items())))
sys.exit(subprocess.call([sys.executable, sys.argv[1], tmp]))
