# DISCPORTBENCH b3, PSP-3008 (model 8), 333 MHz, 2026-12-24

Three complete runs, no wrong data. They differ by at most 0.5 %. Clock loop 30 256 us at the start, 30 285 at the end in all. ARK's
Memory Stick cache was on: `mscache:16k`, `infernocache:lru`. All rows: [tables.md](tables.md). What is measured, and the limits:
[bench README](../../../discportbench/README.md).

Logs 05 to 07 are build 3. 03 and 04 are build 2, whose log thread wrote nothing; its other rows agree with build 3 except where
said below. `b1_incomplete/` holds build 1, which stopped at the open-file limit; not used.

## The open-file limit

**The PSP opened 10 files at the same time, the 11th failed with 0x80020320.** The number is for the whole program: disc files, log,
saves. An emulator without this limit hides the error. A port needs a cache of open files and must keep some handles free.

## Files or one image

100 reads of 32 KB, ms a read:

| | mostly 6 files: mean, median, 90 % | all 48 alike: mean, median, 90 % |
|---|---|---|
| a file for each place, opened for every read | 18.8, 18.8, 19.2 | 18.9, 18.9, 19.3 |
| 4 stay open | 10.8, 3.8, 19.2 | 18.1, 18.9, 19.4 |
| 8 stay open | 7.7, 3.3, 19.1 | 17.6, 18.9, 19.4 |
| 9 stay open, all that go | 7.5, 3.3, 19.1 | 17.2, 18.9, 19.4 |
| **one image** | **4.5, 4.6, 5.3** | **5.0, 4.9, 6.3** |

- **A read that must open its file takes 19 ms, more than half a picture at 30 Hz.** Open handles help only while the game stays with
  few files; the slow reads remain.
- **One image never opens anything:** 90 % of the reads end within 5.3 to 6.3 ms, wherever they go.
- Reads all over 256 MB take 5.0 ms, within the first 4 MB 3.2 ms. From 128 to 256 MB nothing more was added. The seek call itself
  takes 20 us. A 4 GB image was not tested.

## Small reads

MiB a second, consecutive reads:

| KB a read | to a 64-byte line | 16 bytes off | 16 off, aligned buffer and copy | 64 KB read-ahead and copy |
|---|---|---|---|---|
| 2 | 9.6 | 8.2 | 8.9 | **13.7** |
| 8 | 11.4 | 10.9 | 10.2 | **13.7** |
| 16 | 11.8 | 11.6 | 10.3 | **13.0** |
| 32 | 14.6 | **9.1** | 12.5 | 13.1 |
| 64 | 15.4 | 11.3 | 13.0 | - |
| 256 | 16.0 | 14.5 | 13.3 | - |

- Read ahead for reads of up to 16 KB: 11 to 43 % faster, even with the copy.
- From 32 KB on read straight into the game's memory if the address is on a 64-byte line.
- **An address off the line costs most at 32 and 64 KB** (61 % and 37 % more time). There a buffer and a copy are faster; below 32 KB
  and at 256 KB they are slower. With ARK's cache off this may differ.

## Loading while the game runs

128 KB every third picture, 1.25 MB a second. The game's CPU work is 20 or 30 ms a picture, 33.4 ms are allowed. 72 pictures:

| who reads | 20 ms: longest picture, late | 30 ms: longest picture, late, pictures/s | 30 ms: data after, median / most |
|---|---|---|---|
| nobody | 20.0, 0 | 30.1, 0, 29.97 | |
| the game thread | **40.8**, 3 | **50.8, 24, 25.5** | 50 / 67 ms |
| a thread below the game | 20.1, 0 | 30.1, 0, 29.97 | **100 / 189 ms**, 2 requests refused |
| a thread above the game | 25.1, 0 | 35.1, 1, 29.8 | 33 / 50 ms |
| above, in 32 KB pieces | 26.3, 0 | 36.3, 2, 29.6 | 33 / 50 ms |
| `sceIoReadAsync` | 20.2, 0 | 30.1, 0, 29.97 | **100 / 167 ms**, 2 requests refused |
| `sceIoReadAsync`, priority raised | 25.1, 0 | 35.1, 1, 29.8 | 33 / 50 ms |
| above, and another thread writes a log | 25.1, 0 | 35.1, 1, 29.8 | 33 / **100 ms** (at 20 ms of work **234 ms**, 2 requests refused) |
| above, and the game thread writes a log | **40.9**, 5 | **50.9**, 6, 28.6 | 33 / 50 ms |

- **Reading in the game thread makes loading pictures up to 21 ms longer.** At 30 ms of work all 24 came late.
- **A reader above the game takes 1.6 ms from most loading pictures, 5 ms at most.** Data is there at the next picture.
- A reader below the game takes nothing, but starves when the game is busy: data after 3 to 6 pictures.
- `sceIoReadAsync` with a raised priority equals the own thread above the game; without it, the thread below.
- Pieces of 32 KB only add work.
- **A log written by the game thread undoes all this:** 5 writes of 1 KB (open, append, close) in 72 pictures, 5 or 6 late ones of 41
  to 51 ms. In both runs of build 2 one picture took 149 ms.
- **A log written by another thread costs no picture, but the card does one thing at a time:** once the disc data came after 234 ms
  instead of 33 (seven pictures), and two requests found the last one still busy. The median stayed at 33 ms.
- The longest wait hit whichever way wrote the log first: the game thread in build 2, the log thread in build 3. Creating the file is
  the likely reason; it was not measured apart.

## Recipe

1. Keep the disc in one image, or join the files a game streams from. Keep the unpacked files only for what is loaded once.
2. With files: at most 6 or 7 open, the rest of the 10 handles for log and saves. Test the limit, an emulator may not have it.
3. Read in an own thread above the game, or with `sceIoReadAsync` and `sceIoChangeAsyncPriority`. Whole requests, not pieces.
4. If the game never waits for its data, a reader below it costs nothing. Most games do wait.
5. Up to 16 KB: 64 KB read-ahead. From 32 KB: straight to the target, through a buffer only at 32 to 64 KB off a 64-byte line.
6. Never open, write or close a file in the game thread while it plays. Another thread may, but then disc data can be 100 to 230 ms
   late: write logs and saves rarely, and not while the game streams.

Not measured: images above 256 MB, a fragmented card, other models and cards, ARK's cache off, a log file that stays open,
whether a given game stands data that comes sooner or later than from a DVD.
