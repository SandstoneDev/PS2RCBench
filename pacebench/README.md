# PACEBENCH

A PS2 game counts EE cycles and vblanks, the PSP has a real clock and a 59.94 Hz display. What it costs to keep the two together,
and which way of waiting, showing frames and loading works. Measured on hardware:
[results](../results/pacebench/2026-12-24/README.md). All code is synthetic.

| part | contents |
|---|---|
| clock | cycles of one step of virtual time in three designs, of a loop back-edge check, of EE cycles to us, of reading the real clock |
| wait | waits of 0.1 to 16 ms by `DelayThread`, a short sleep plus a spin, an alarm, a spin: how late, how much CPU stays free; the display's real frequency |
| loop | a guest loop that polls memory until an interrupt: every turn counted, or a jump to the next event |
| frame | 48 frames of five series of loads, shown in seven ways: frames a second, evenness, delay from the start of a frame to the screen |
| logic | a game with 60 steps a second: a picture after every step, two steps a picture, steps by the clock, one step of double length: game speed and pictures a second |
| boot | a loader and a loading screen: virtual time free, tied to the clock while idle, pulled up to the clock; then the first 30 frames of the game with the clocks 400 ms apart |

Work is a timed loop that touches no memory, so loads are the same in every run and way. Frames are not drawn: a vblank handler
decides which finished frame is on the screen and notes when. The loader charges a fifth of its real cost as virtual time; the
ratio of a real game differs, so the seconds of "boot" show the mechanism, not a gain to expect.

Limits: "clock" is a hot loop with everything in the caches. "loop" shows the gain of a jump; that a loop only waits has to be
proven for each game. Buffers, tearing and the delay to the screen are modelled from vblanks, not seen on the panel.
"Most" in "wait" is the longest of 40 waits, not a bound.

Not measured: the GE's share of a frame, a second busy thread such as sound, a real game's loading.

Build: `bash tools/build.sh pacebench` (WSL, pspdev). Tables: `python tools/analyze.py pacebench_01.txt pacebench_02.txt`.
