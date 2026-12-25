# PACEBENCH b1, PSP-3008 (model 8), 333 MHz, 2026-12-24

Two complete runs, 0 wrong results in both, clock loop 30 289 us at the start of both, 30 242 / 30 241 at the end. Outside "wait"
the runs differ by at most 0.1 %. All rows: [tables.md](tables.md). What is measured, and the limits:
[bench README](../../../pacebench/README.md).

## Keeping virtual time

CPU cycles, hot in the caches:

| operation | cycles |
|---|---|
| add cycles, look at a table of 64 alarms every time | 1135; with 8 alarms in use 1335 |
| add to a 64-bit time, compare with the cached next event | 31 as a call, 22 inline |
| count a 32-bit word down to the next event | 14 as a call, **6 inline** |
| back-edge counter in memory | 10; also storing the loop's address 11 |
| EE cycles to us by 64-bit divisions | 420; by one multiplication **16** |
| `sceKernelGetSystemTimeLow` / `Wide`, `sceDisplayGetVcount` | 183 / 269, 148 |

- Caching the next event is what matters: 1135 to 31 cycles. The countdown saves another 16 to 17 on every charge.
- The 64-bit time then moves only at events. Code that reads the time must add what the countdown has used up.

## Waiting for a moment

A low-priority thread keeps the CPU busy. Late in us (median / 90 %), and the share of the CPU left to that thread:

| wait | `DelayThread` | cut short by 300 us, then spin | alarm and semaphore |
|---|---|---|---|
| 0.1 ms | 115 / 117, 90 % | - | 165 / 168, 69 % |
| 0.5 ms | 13 / 18, 95 % | 0 / 1, 39 % | 52 / 56, 85 % |
| 2 ms | 14 / 20, 99 % | 0 / 1, 85 % | 53 / 61, 96 % |
| 16 ms | 21 / 22, 100 % | 0 / 1, 98 % | 67 / 68, 99 % |

- **For frame pace plain `DelayThread` is enough:** about 20 us late, and it leaves the CPU free.
- A wait of 0.1 ms took 0.2 ms. Below 0.5 ms, spin or do not wait.
- An alarm with a semaphore is later than `DelayThread` and costs more.
- PSPBench found about 220 us for `DelayThread(1)` and `(100)`, close to the 215 us in all that a wait of 0.1 ms takes here. That fits
  a shortest sleep of about 0.2 ms rather than lateness added to every wait; waits of 1 us were not repeated here.

## Guest wait loops

A guest loop polls memory until an interrupt handler changes it. One turn stands for 8 EE cycles:

| the guest waits | every turn counted, 64 turns a check | jump to the next event, 64 turns | the same, 1024 turns |
|---|---|---|---|
| 0.5 ms | 1.03 ms | 0.011 ms | 0.115 ms |
| 2 ms | 4.12 ms | 0.011 ms | 0.115 ms |
| 8 ms | 16.5 ms | 0.011 ms | 0.115 ms |

- **A counted-out wait takes twice as long as on the PS2:** a turn costs 18.7 PSP cycles (56 ns) and stands for 27 ns.
- The jump costs two check periods, whatever the wait. A period of 64 turns makes that 11 us and only 3 % more per turn than 1024.

## Showing frames

The display runs at 59.9405 Hz. Pictures a second (mean deviation of a frame's time), and ms from the start of a frame to the screen:

| load | next vblank or 2 vblanks, 2 buffers | 33.37 ms by the clock, 3 buffers | 2 vblanks at least, 3 buffers |
|---|---|---|---|
| 28 +- 2 ms | 29.97 (0), 33 ms | 29.97 (0), 42 ms | 29.97 (0), 64 ms |
| 30 +- 8 ms | 26.4 (6.5 ms), 38 ms | 29.97 (0.7 ms), 41 ms | **29.97 (0)**, 61 ms |
| 38 +- 4 ms | **20.0** (0), 50 ms | 26.2 (6.9 ms), 47 ms | 26.2 (6.9 ms), 46 ms |
| 26 ms, 60 every 16th | 28.1 (4.2 ms), 35 ms | 29.3 (4.4 ms), 43 ms | **29.97 (0)**, 62 ms |

- **Two buffers drop to 20 a second as soon as a frame needs more than 33.4 ms.** Three buffers keep what the CPU can do.
- A queue of three buffers hides uneven frames completely while the mean stays below 33.4 ms. Its price is 20 to 30 ms of delay.
- The clock with three buffers is the compromise: nearly as even, 3 to 9 ms more delay than two buffers.
- Put the clock's moment in the middle between vblanks. Due right at the vblank, every frame came 8 ms later (50 against 42).
- **PAL:** 25 pictures a second on this display stand 2 or 3 vblanks (27 and 18 of 45). The mean deviation of 8 ms is built in.

## 60 steps a second and 30 pictures

Game speed (pictures a second). L is one step, R one picture:

| L + R, ms | picture after every step | 2 steps a picture | steps by the clock, 4 at most | one step of double length |
|---|---|---|---|---|
| 3 + 8 | 100 % (59.9) | 100 % (30.0) | 100 % (30.0) | 100 % (30.0) |
| 4 + 14 | 92 % (55.5) | 100 % (30.0) | 100 % (30.0) | 100 % (30.0) |
| 6 + 18 | 70 % (42.2) | 100 % (30.0) | 98 % (30.0) | 100 % (30.0) |
| 10 + 12 | 76 % (45.4) | 100 % (30.0) | 98 % (30.0) | 100 % (30.0) |
| 14 + 20 | 49 % (29.5) | 70 % (21.0) | 88 % (13.2) | **98 % (29.5)** |

The window is about 1.2 s: one step more or less at its ends is 1.4 to 1.6 %, so 98 % and 100 % are the same.

- A game that draws after every step runs in slow motion as soon as L + R passes 16.7 ms.
- **Two steps a picture** is right while 2L + R stays below 33.4 ms, and it keeps the game's logic as it is.
- Above that, steps by the clock save the speed but not the pictures: 13 a second.
- One step of double length costs least, but the game must accept another time step. That is a question to each game.

## Loading

A model: a loader that charges a fifth of its real cost as virtual time, and a loading screen drawn at every guest vblank.

| virtual time | real ms | guest ms | loading screens drawn |
|---|---|---|---|
| runs free | **1616** | 1735 | 104 |
| idle time waits for the clock | 2304 | 1735 | 104 |
| is pulled up to the clock | 2573 | 2570 | 154 |

- **Never pull virtual time up to the clock while loading:** more guest vblanks, more loading screens, less loading. The GTA SA port
  saw the same: 55 s to the first game frame instead of 100.
- The ratio is the model's, not a gain to expect in a game.

The first 30 frames after it (1001 ms is right):

| the guest's clock is | as it is | clocks set equal |
|---|---|---|
| 400 ms ahead | 1401 ms, one frame of **433 ms** | 1001 ms |
| 400 ms behind | 601 ms: the game runs too fast | 1001 ms |

Set the clocks equal once, at the first frame of the game, and after every film or pause.

## Recipe

1. Count virtual time down in one 32-bit word to the next event; convert to us by multiplication.
2. List the game's pure wait loops and jump to the next event in them. Check every 64 turns.
3. Pace only when the guest is idle, with `DelayThread`, never by a spin over milliseconds.
4. Load with free virtual time, then set the clocks equal at the first frame.
5. Aim at 30 pictures: 3 buffers and a cap. By the clock where controls must feel quick, by 2 vblanks where evenness matters more.
6. Draw every second step. Change the length of a step only if the game's logic allows it.

Not measured: the GE's part of a frame, a sound thread at the same time, a real game's loading, whether skipping a given loop is safe.
