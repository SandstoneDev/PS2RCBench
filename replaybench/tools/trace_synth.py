"""trace_synth.py DIR - a synthetic trace in the format of ../README.md: 4000 functions, 12 subsystems, 3 frames.
Frames a and b are the same scene, c another one. Invented numbers, fixed seed."""
import os
import random
import sys

N, SUBS = 4000, 12
out = sys.argv[1]
os.makedirs(out, exist_ok=True)
rng = random.Random(20261225)
size = [max(16, min(16384, int(rng.lognormvariate(5.9, 1.0)) & ~3)) for _ in range(N)]
sub = sorted(rng.randrange(SUBS) for _ in range(N))                       # source order keeps subsystems together ...
for _ in range(N // 5):                                                    # ... mostly
    i, j = rng.randrange(N), rng.randrange(N)
    sub[i], sub[j] = sub[j], sub[i]
member = [[i for i in range(N) if sub[i] == s] for s in range(SUBS)]
for m in member:
    rng.shuffle(m)
level = {f: k * 5 // len(m) for m in member for k, f in enumerate(m)}      # calls go to a deeper level only
common = [f for f in range(N) if level[f] == 4][:60]                       # small helpers everybody calls
for f in common:
    size[f] = 32 + 4 * rng.randrange(30)
calls = {}
for f in range(N):
    deeper = [g for g in member[sub[f]] if level[g] > level[f]]
    c = []
    if level[f] < 4 and deeper:
        for _ in range(rng.randrange(1, 6)):
            r = rng.random()
            g = rng.choice(common) if r < 0.25 else rng.choice(deeper)
            c.append((4 * rng.randrange(size[f] // 4), g, rng.choice((0.3, 0.7, 1.0)), rng.choice((1, 1, 1, 2, 5))))
    calls[f] = sorted(c)
with open(out + "/funcs.txt", "w") as h:
    for f in range(N):
        h.write("%d %d %d\n" % (f, size[f], sub[f]))


def frame(name, scene, seed):
    r, ev = random.Random(seed), []

    def visit(f, site):
        ev.append("C %d %d" % (f, site))
        touched = 0
        for s, g, p, times in calls[f]:
            if r.random() < p:
                for _ in range(times):
                    visit(g, s)
                touched = s + 4
        ev.append("R %d %d" % (f, max(touched, int(size[f] * r.uniform(0.3, 1.0)) & ~3)))
    for s in range(SUBS):
        tops = [f for f in member[s] if level[f] == 0]
        random.Random(scene * 100 + s).shuffle(tops)
        for f in tops[:14]:
            for _ in range(1 + f % 4):                                      # several objects one after another
                visit(f, 0)
    open(out + "/calls_%s.txt" % name, "w").write("\n".join(ev) + "\n")
    print("frame %s: %d events" % (name, len(ev)))


frame("a", 1, 1)
frame("b", 1, 2)
frame("c", 2, 3)
