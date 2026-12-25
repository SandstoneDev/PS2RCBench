# GSGEBENCH, 2026-12-24

Build 1, EBOOT md5 `d93e170c7281da03249be5e73020dec3`. Real PSP (`kuKernelGetModel` = 8), ARK `cpuclock:333`. Two runs.
Clock loop 30 262 / 30 263 us at the start, 30 289 / 30 234 us at the end (333 MHz = about 30 250). All tables:
[tables.md](tables.md). Means of the two runs.

The runs differ by at most 2.2 %. The control rows A and C differ by up to 1.5 %, except in CT32 -> 5551 (2.6 %).

**The GE logs end with INCOMPLETE because of a mistake in the bench's own check, not in the drawing.** After "add half of
the source to black" the check wants no black word. In 16 bits one word has to be black: the source's first two pixels are
1/31, 1/63, 1/31, and half of that is 0. A calculation over the whole source gives exactly this one word; the logs show one
word in each of the 5 rounds, in the three 16-bit "add" cases, in both runs. `analyze.py` accepts exactly this and nothing
else. All other results were right, including the exact pixel comparison of every copy.

## Textures: cold, write-back included

Microseconds at 333 MHz.

| source -> GE | method | 128 x 128 | 256 x 256 |
|---|---|---|---|
| 8-bit, linear | byte by byte | 783 | 3131 |
| | words | 167 | 680 |
| | VFPU + `CACHE 0x18` | 89 | 353 |
| 8-bit, GS order | unscramble, then swizzle | 1266 | 5094 |
| | one pass, table | 419 | 1665 |
| | one pass, words | 271 | 1087 |
| 4-bit, linear | words | 81 | 339 |
| | VFPU + `CACHE 0x18` | 41 | 182 |
| 4-bit, GS order | one pass, table | 892 | 3595 |
| 32-bit, linear | -> 8888 with alpha | 999 | - |
| | -> 5551 | 1182 | - |

- A direct pass from the GS's order to the GE's is 3 to 4.7 times faster than two passes.
- One 256 x 256 8-bit texture in GS order costs 1.1 ms at best: 3 % of a 30 fps frame. Convert while loading, never while
  drawing.
- A palette of 256 colours: 16 us (8888) to 18 us (4444, 5551).

## Meshes: 128 meshes of 64 vertices

| form | CPU, cycles a vertex | GE, us: strips of 64 | 32 | 16 | 8 |
|---|---|---|---|---|---|
| strips, 16-byte vertices, field by field | 80 | 811 | 530 | 500 | 602 |
| **strips, 12-byte vertices, by words** | 66 | 811 | 526 | 416 | 503 |
| degenerate strip | 71-79 | 812 | 532 | 444 | 488 |
| one triangle list | 123-151 | 1169 | 1121 | 1046 | 898 |

- Keep the game's strips: one PRIM a strip. A triangle list costs about twice as much on the CPU and 1.4 to 2.5 times on
  the GE. Joining strips with degenerate triangles gains 3 % at 8 vertices a strip and loses 7 % at 16.
- Columns are not comparable with each other: the strip length changes the shape and number of the triangles.

## A frame of 128 meshes: CPU time

| method | us a frame | cycles a mesh |
|---|---|---|
| convert every frame | 1991 | 5179 |
| cached vertices, commands every frame | 508 | 1322 |
| **cached list, CALL** | 55 | 142 |
| table lookup + CALL | 76 | 197 |
| lookup + checksum of the source + CALL | 871 | 2266 |

The D-cache is warm; cold: 1982, 535, 97, 116, 867.

- A cached list saves 97 % of the CPU time. On the GE a CALL a mesh costs 36 us more for the frame (0.28 us a mesh).
- Checking the source by a checksum costs 11 times the lookup, 44 % of converting. Invalidate by address when the game
  writes or uploads the data, not by reading it again.

## Full-screen passes, 480 x 272: GE time, us

| pass | 32 bit: one sprite | 32-pixel columns | 16 bit: one sprite | 32-pixel columns |
|---|---|---|---|---|
| flat colour | 410 | - | 273 | - |
| copy | 6449 | 1071 | 3283 | 657 |
| copy, bilinear | 7277 | 1158 | 3647 | 745 |
| add, bilinear | - | 1158 | - | 745 |
| to half size, bilinear | 3050 | 846 | 1512 | 538 |
| add from half size, bilinear | 3652 | 555 | 3748 | 561 |

- **Never copy the frame with one sprite.** Columns are 2.8 to 6.7 times faster. Of the copies, 32 pixels a column is best
  in 32 bits and 64 in 16 bits; 16 to 128 are within 12 %.
- Adding costs the same as copying. A glow at half size (down + add) is 1.4 ms in 32 bits, 1.1 ms in 16.
- Half of a dark 16-bit colour (1/31) added to black is 0: long chains of 16-bit blends lose dark tones.

## Not measured

- 4-bit GS order by words: only the table was written; the 8-bit result suggests a gain, it is not a number.
- GIF packets built by the VU1 in a real game; how often a real game changes its data (the hit rate of a cache).
- GS effects without a GE counterpart (destination alpha, channel shuffles).
- Elapsed time of a frame with the CPU and the GE working at once. The GE meshes are small, with a texture that fits the
  texture cache.
