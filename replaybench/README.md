# REPLAYBENCH

ICBENCH's question about link order, asked with a recorded sequence of calls: which order of the functions causes the fewest
instruction-cache misses, and what they cost. Built, never run on hardware.

The PC tool turns a trace into runs of 64-byte blocks (function, first block, number of blocks), computes the orders and a model of
the cache, and packs all of it into `replay.bin`. The PSP program builds synthetic code with the sizes and places of each order in
memory and executes the recorded runs. Bodies are not the game's: only sizes, places and sequence are.

## State: closed by a model, not measured on a PSP

One real port (15 973 functions, 11.8 MB of code, 2 248 functions executed) was traced: two scenes, windows of 40 million
instructions. Orders were made from one window of each scene and tested on four others. A model of the cache (16 KB, 2 ways, 64-byte
lines, LRU), not the console:

| order | misses per 1000 instructions, four windows | against the current order |
|---|---|---|
| current (made earlier from a profile) | 8.8, 10.2, 9.9, 9.6 | |
| current, on 64-byte lines | 8.9, 10.4, 10.0, 9.2 | -3.5 to +1.7 % |
| first use | 8.2, 9.6, 8.4, 9.0 | -6.3 to -15.4 % |
| first use, on 64-byte lines | 8.0, 9.3, 8.5, 8.7 | -8.9 to -14.7 %, mean -10.5 % |
| random | 10.3, 11.9, 11.9, 10.7 | +11.8 to +19.4 % |
| no conflicts at all (256 lines, fully associative) | 7.2, 8.4, 7.6, 8.1 | |

- The limit for going on was set before: 15 % fewer misses. No order reached it over all windows, so the idea was dropped.
- **Much of a gain is luck.** With the two training windows swapped the same recipe gave -7.2 to -13.0 % (mean -9.2 %), and single
  windows moved by up to 8 points. A second, separately written model made its own order: -7.8 % in the mean. For the current order
  both models agree to the last digit shown.
- Most misses come from the amount of code executed, not from its order: even without conflicts about 80 % of them remain.
- This order was already a good one. A port linked at random has more to win.

The model for such address traces: `tools/line_trace_sim.c`. The trace is a game's and stays local.

## Trace files (text)

| file | lines |
|---|---|
| `funcs.txt` | `id bytes subsystem` in the original order; `G bytes` for a gap of functions that no frame calls; `B address` start of the code |
| `calls_<frame>.txt` | `C id [site]` entry, called from byte `site` of the caller; `T id [site]` the same without return; `R id [bytes]` return, `bytes` = code this visit has touched; `S thread` another thread's stack; `O id byte` a function open since before the frame, outermost first |
| `order_current.txt` | ids (and `G bytes`) in the current order, optional |

Orders are computed from the first frame in alphabetical order and tested on all; the others show whether an order only fits the frame
it was made from. Orders: source, source on 64-byte lines, subsystem then calls (and on lines), first call, random, callers and
callees together (C3, clusters up to 16 KB, and on lines), the current one.

What a function executes is not in a plain trace. `--body full`: from the last call site to the end of the function (too much).
`--body sites`: nothing after the last call site. `R id bytes` settles it. Neither is a bound: whole stretches between call sites
count as executed in both. If the ranking of the orders differs between them, the trace is too coarse.

Row "no misses": runs of the same lengths inside 8 KB of code. Its last blocks differ in size, so scale it before subtracting:
cycles(order) - instructions(order) * cycles("no misses") / instructions("no misses"), an estimate. Differences between orders need
no estimate: instructions, data and table are the same. They are cycles of a quiet memory bus; the bodies are synthetic, so a
percentage of this frame is not a percentage of the game's frame.

Limits: 16384 functions, 12 MB of code, 1000000 runs a frame, 8 frames. Functions below 32 bytes are made 32 bytes long.

    python tools/trace_synth.py data/synth          a synthetic trace in this format
    python tools/replay_pack.py data/synth out/replay.bin [--body full|sites]     orders, model, file
    bash tools/build.sh replaybench                 (WSL, pspdev)

A real game's trace stays local: `data/` and `replay.bin` are not part of the repository.
