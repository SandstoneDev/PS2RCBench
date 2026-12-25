# Engine knobs: what a port gains by drawing and simulating less

Russian: [ENGINEKNOBS.ru.md](ENGINEKNOBS.ru.md)

Every other part of this repository is synthetic. This one is not: it is one real port, *GTA: San Andreas* (PS2) recompiled with PS2RC,
on a PSP-3000 series console at 333 MHz. The prices are those of this game, this scene and these builds. The method and the order in
which to try the knobs carry over; the milliseconds do not.

## How it was measured

- One fixed place in a city at noon, no input. The player is moved there 70 s after the start; 12 s later 120 s are
  measured in twelve windows of 10 s. The last three windows are 2 %
  faster than the first three on average. The profiler was off.
- Each stage changes one thing or one named set. The reference is the mean of the nearest control stages before and after it.
- ms = 1000 / mean pictures per second. The game is limited to 30 a second.
- Three chains of runs in December 2026: A (settings), B (things really switched off), C (a faster build). Compare within a
  chain.
- The clock loop gave 333 MHz in every stage.
- **Noise.** Controls without people and cars spread over 0.7 ms in chain A and 2 ms in chain B; with them, almost 5 ms.
  Nearly every stage ran once. Below, "none seen" means the change is inside that spread, not that it is zero.
- "Density" is the setting for people and cars in percent of the game's own. 25 gave about 5 people and 3 cars, 10 about 2 and
  1.

Data: [windows.csv](../results/engineknobs/2026-12/windows.csv), [all rows](../results/engineknobs/2026-12/tables.md),
[script](../results/engineknobs/2026-12/analyze.py).

## Settings a player can live with

| knob | from, to | people and cars | ms a picture | change |
|---|---|---|---|---|
| **density** | 25 to 10 (chain C, the rest reduced) | 5.6, 3.6 to 2.1, 1.0 | 64.1 to 45.8 | **-18.3** |
| | the same in chain A | 5.2, 3.3 to 2.0, 1.0 | 71.5 to 52.6 | **-18.9** |
| | 25 to 0 (chain A, controls) | 5.4, 3.1 to none | 77.4 to 50.9 | **-26.5** |
| level-of-detail distance | 100 to 60 % | none | 51.1 to 48.6 | -2.5 |
| draw distance | 180 to 112 m | none | 51.1 to 49.6 | -1.5 |
| both, and water off | as above | 5.6, 3.6 | 67.1 to 64.1 | -3.0, inside the noise |
| textures at half size | with mipmaps already on | none | 50.8 to 51.9 | none seen |
| sound: 8 voices for 16, no interpolation | | 5.0, 3.3 | 77.7 to 77.9 | none seen |
| lights on a model | 4 to 1 | 5.2, 3.1 | 77.7 to 78.1 | none seen |
| filter, glow, sky effects, shadows, trails off | all together | 5.6, 3.2 | 66.7 to 67.1 | none seen |
| everything above except density | | none | 50.8 to 44.5 | -6.2 |
| | | 5.2, 3.3 | 76.9 to 71.5 | -5.5 (two runs: -3.1, -7.9) |

## Where the picture time goes

These are measurements, not settings: the thing is not drawn, or does not run at all.

| switched off | people and cars | ms a picture | change |
|---|---|---|---|
| buildings not drawn | none | 52.4 to 40.6 | **-11.9** |
| draw distance and detail at the minimum | none | 52.4 to 42.4 | **-10.0** |
| people and cars not drawn, still simulated | 5.1, 3.2 | 81.6 to 73.4 | **-8.1** |
| the whole sound system | none | 52.4 to 47.1 | **-5.3** |
| textures of the 3D world | none | 50.6 to 48.3 | -2.3 |
| all pixels (a 1 x 1 clipping rectangle) | none | 50.6 to 49.0 | -1.6, inside the noise |
| sky | none | 51.6 to 52.1 | none seen |
| 2D and status display | none | 51.6 to 51.1 | none seen |
| all of these, except the pixels and the distance | none | 51.5 to 33.9 | -17.7 or more, it met the 30 a second limit |

## What follows

1. **Find out first whether pixels cost anything.** One run with a 1 x 1 clipping rectangle answers it. Here all pixels
   together were worth 1.6 ms of 50, less than the controls differ among themselves. After that nobody needs to try a lower
   resolution, smaller textures or cheaper effects one by one: the processor was the limit.
2. **Things that think cost more than things that are looked at.** In chain B about 5 people and 3 cars cost 30 ms (81.6
   against 51.4), and leaving them undrawn saved only 8. Roughly three quarters is everything but drawing: behaviour,
   animation, collisions. The density knob reaches both parts.
3. **Then distance and level of detail:** 1.5 to 2.5 ms for steps a player may accept, 10 ms at the minimum, which was a
   measurement and not a setting to play with.
4. **Do not take picture quality away for nothing.** Filter, glow, sky effects, shadows and full textures could stay: no gain
   was seen from removing them.
5. **Sound may cost as much as a graphics setting.** 5.3 ms went to the sound system of this build. Switching it off is no
   solution; making it cheaper is: see [SNDBENCH](../results/sndbench/2026-12-24/README.md) and
   [MEPORTBENCH](../results/meportbench/2026-12-24/README.md).
6. **Gains do not simply add up.** Measure the preset as a whole as well, twice, with controls around it.
7. **A switch may turn on the slow way instead.** In this port "native world off" does not remove the world, it runs the PS2's
   own drawing code. Check in the log what a knob really did.

An engine whose limit is the GE will give another order: there pixels, textures and effects come first.

## Order of work for another game

1. A fixed scene, controls before and after, the clock in every log.
2. The 1 x 1 clipping rectangle, then nothing drawn, then no sound, then no characters. Four runs show where the time is.
3. Only then the knobs of the part that turned out expensive.
4. Differences below the spread of the controls are "none seen". Repeat or lengthen the run instead of believing them.

## Not measured

- Night, rain, driving, interiors, missions: one scene by day only.
- The game's own density (100): these runs used 0 to 25.
- Each effect alone, water alone; particles apart from the rest.
- Sound off with people and cars; missions that wait for speech.
- Other games and engines. That buildings, people and distance come first elsewhere is an expectation, not a result.
