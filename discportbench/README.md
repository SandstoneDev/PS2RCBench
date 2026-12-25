# DISCPORTBENCH

A PS2 game reads its disc in sectors of 2048 bytes. How a port should answer from the Memory Stick. Measured on hardware:
[results](../results/discportbench/2026-12-24/README.md).
The bench writes its own synthetic data on the first start, 270 MB in `disc/` next to the EBOOT; every sector read is checked.

| part | contents |
|---|---|
| layout | 100 reads of 32 KB from 48 places: a file for each place, opened for every read or 4, 8 and as many as the firmware allows kept open; one image. Requests that mostly stay with 6 files, and requests to all alike |
| seek | 32 KB reads anywhere in the first 4 MB up to all 256 MB of an image: does the price grow with the distance |
| size | consecutive reads of 2 to 256 KB: to a 64-byte line, 16 bytes off, 16 bytes off through an aligned buffer, through a 64 KB read-ahead buffer |
| stream | a game with 30 pictures a second and 20 or 30 ms of CPU work that asks for 128 KB every third picture: read by the game thread, by a thread below or above it, by `sceIoReadAsync` with and without a raised priority; with a log written at the same time |

Already measured by PSPBench (MSBENCH) and not repeated: the card's top speed, opening files in deep folders, ARK's cache settings,
writing speed.

Limits: 256 MB, not the 4 GB of a DVD image. The files lie in one folder. ARK's Memory Stick cache is logged, not changed. In
"stream" the game looks for its data once a picture, so "data after" comes in steps of 33 ms, as it does for a game.

Build: `bash tools/build.sh discportbench` (WSL, pspdev). Tables: `python tools/analyze.py discportbench_01.txt discportbench_02.txt`.
