# PACEBENCH, 2026-12-24: all rows, mean of two runs

| operation | cycles |
|---|---|
| charge: look at 64 alarms every time | 1135 |
| charge: the same with 8 alarms in use | 1335.1 |
| charge: 64-bit time and cached next event, a call | 31 |
| charge: 32-bit countdown to the next event, a call | 14 |
| charge: 64-bit time and cached next event, inline | 22 |
| charge: 32-bit countdown to the next event, inline | 6 |
| back-edge: counter in memory | 10 |
| back-edge: counter and address in memory | 11 |
| cycles to us: 64-bit divisions | 420.4 |
| cycles to us: one multiplication | 16 |
| sceKernelGetSystemTimeWide | 269.2 |
| sceKernelGetSystemTimeLow | 183.05 |
| sceDisplayGetVcount | 148 |

runs differ at most 0.1 % (sceKernelGetSystemTimeLow)

| wait us | how | late median us | 90 % | most | CPU left % |
|---|---|---|---|---|---|
| 100 | DelayThread | 115 | 116.5 | 122.5 | 89.55 |
| 100 | alarm and semaphore | 165 | 167.5 | 203 | 68.65 |
| 100 | spin | 0 | 1 | 14 | 0 |
| 500 | DelayThread | 13 | 18 | 19.5 | 95.4 |
| 500 | DelayThread cut short, then spin | 0 | 1 | 1 | 39.05 |
| 500 | alarm and semaphore | 52 | 56 | 102 | 84.55 |
| 500 | spin | 0 | 1 | 1 | 0 |
| 1000 | DelayThread | 13 | 18.5 | 20.5 | 97.8 |
| 1000 | DelayThread cut short, then spin | 0 | 1 | 1 | 69.1 |
| 1000 | alarm and semaphore | 52 | 56 | 72.5 | 92.15 |
| 1000 | spin | 0 | 1 | 1 | 0 |
| 2000 | DelayThread | 13.5 | 20 | 21.5 | 98.85 |
| 2000 | DelayThread cut short, then spin | 0 | 1 | 1 | 84.55 |
| 2000 | alarm and semaphore | 52.5 | 60.5 | 73.5 | 95.8 |
| 2000 | spin | 0 | 1 | 1 | 0 |
| 5000 | DelayThread | 14 | 20.5 | 22.5 | 99.5 |
| 5000 | DelayThread cut short, then spin | 0 | 1 | 1 | 93.8 |
| 5000 | alarm and semaphore | 57.5 | 62.5 | 83 | 98.1 |
| 5000 | spin | 0 | 1 | 18 | 0 |
| 16000 | DelayThread | 21 | 22 | 22.5 | 99.8 |
| 16000 | DelayThread cut short, then spin | 0 | 1 | 1 | 98.05 |
| 16000 | alarm and semaphore | 66.5 | 68 | 77.5 | 99.3 |
| 16000 | spin | 0 | 1 | 1 | 0 |

| guest waits us | how | real us | turns |
|---|---|---|---|
| 500 | every turn counted, 64 turns a check | 1032.2 | 18432 |
| 500 | every turn counted, 1024 turns a check | 1002.2 | 18432 |
| 500 | jump to the next event, 64 turns a check | 11.2 | 128 |
| 500 | jump to the next event, 1024 turns a check | 115 | 2048 |
| 2000 | every turn counted, 64 turns a check | 4117.5 | 73728 |
| 2000 | every turn counted, 1024 turns a check | 3997.4 | 73728 |
| 2000 | jump to the next event, 64 turns a check | 11.2 | 128 |
| 2000 | jump to the next event, 1024 turns a check | 115 | 2048 |
| 8000 | every turn counted, 64 turns a check | 16528 | 294912 |
| 8000 | every turn counted, 1024 turns a check | 16047.7 | 294912 |
| 8000 | jump to the next event, 64 turns a check | 11.2 | 128 |
| 8000 | jump to the next event, 1024 turns a check | 115 | 2048 |

runs differ at most 0.0 % (2000,every turn counted, 64 turns a check)

| load | how | frames/s | deviation ms | start to screen ms | work ms | spun ms | 1 vblank | 2 | 3 | 4 | 5+ |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 12 +- 2 ms | no waiting (tears) | 82.69 | 0.91 | 12.07 | 12.07 | 0 | 0 | 0 | 0 | 0 | 0 |
| 12 +- 2 ms | next vblank, 2 buffers | 59.94 | 0 | 16.64 | 12.05 | 0 | 45 | 0 | 0 | 0 | 0 |
| 12 +- 2 ms | 2 vblanks at least, 2 buffers | 29.97 | 0 | 33.32 | 12.05 | 0 | 0 | 45 | 0 | 0 | 0 |
| 12 +- 2 ms | 33.37 ms by the clock, 3 buffers | 29.97 | 0 | 42.2 | 12.1 | 0.27 | 0 | 45 | 0 | 0 | 0 |
| 12 +- 2 ms | 2 vblanks at least, 3 buffers | 29.97 | 0 | 65.76 | 12.05 | 0 | 0 | 45 | 0 | 0 | 0 |
| 12 +- 2 ms | 33.37 ms by the clock, due at the vblank | 29.97 | 0 | 50.02 | 12.05 | 0.29 | 0 | 45 | 0 | 0 | 0 |
| 12 +- 2 ms | 40 ms by the clock, 3 buffers (PAL) | 24.98 | 8.01 | 48.64 | 12.08 | 0.28 | 0 | 27 | 18 | 0 | 0 |
| 12 +- 2 ms | 2 vblanks at least, 2 buffers (control) | 29.97 | 0 | 33.32 | 12.05 | 0 | 0 | 45 | 0 | 0 | 0 |
| 28 +- 2 ms | no waiting (tears) | 35.59 | 0.9 | 28.07 | 28.07 | 0 | 0 | 0 | 0 | 0 | 0 |
| 28 +- 2 ms | next vblank, 2 buffers | 29.97 | 0 | 33.32 | 28.05 | 0 | 0 | 45 | 0 | 0 | 0 |
| 28 +- 2 ms | 2 vblanks at least, 2 buffers | 29.97 | 0 | 33.32 | 28.06 | 0 | 0 | 45 | 0 | 0 | 0 |
| 28 +- 2 ms | 33.37 ms by the clock, 3 buffers | 29.97 | 0 | 42.2 | 28.1 | 0.28 | 0 | 45 | 0 | 0 | 0 |
| 28 +- 2 ms | 2 vblanks at least, 3 buffers | 29.97 | 0 | 64.19 | 28.06 | 0 | 0 | 45 | 0 | 0 | 0 |
| 28 +- 2 ms | 33.37 ms by the clock, due at the vblank | 29.97 | 0 | 50.02 | 28.06 | 0.29 | 0 | 45 | 0 | 0 | 0 |
| 28 +- 2 ms | 40 ms by the clock, 3 buffers (PAL) | 24.97 | 8.01 | 48.64 | 28.08 | 0.28 | 0 | 27 | 18 | 0 | 0 |
| 28 +- 2 ms | 2 vblanks at least, 2 buffers (control) | 29.97 | 0 | 33.32 | 28.05 | 0 | 0 | 45 | 0 | 0 | 0 |
| 30 +- 8 ms | no waiting (tears) | 32.93 | 3.61 | 30.28 | 30.28 | 0 | 0 | 0 | 0 | 0 | 0 |
| 30 +- 8 ms | next vblank, 2 buffers | 26.44 | 6.53 | 37.84 | 30.27 | 0 | 0 | 33 | 12 | 0 | 0 |
| 30 +- 8 ms | 2 vblanks at least, 2 buffers | 26.44 | 6.53 | 37.84 | 30.28 | 0 | 0 | 33 | 12 | 0 | 0 |
| 30 +- 8 ms | 33.37 ms by the clock, 3 buffers | 29.97 | 0.74 | 41.16 | 30.3 | 0.16 | 1 | 43 | 1 | 0 | 0 |
| 30 +- 8 ms | 2 vblanks at least, 3 buffers | 29.97 | 0 | 61.25 | 30.27 | 0 | 0 | 45 | 0 | 0 | 0 |
| 30 +- 8 ms | 2 vblanks at least, 2 buffers (control) | 26.44 | 6.53 | 37.84 | 30.27 | 0 | 0 | 33 | 12 | 0 | 0 |
| 38 +- 4 ms | no waiting (tears) | 26.19 | 1.81 | 38.14 | 38.14 | 0 | 0 | 0 | 0 | 0 | 0 |
| 38 +- 4 ms | next vblank, 2 buffers | 19.98 | 0 | 50.01 | 38.15 | 0 | 0 | 0 | 45 | 0 | 0 |
| 38 +- 4 ms | 2 vblanks at least, 2 buffers | 19.98 | 0 | 50.01 | 38.15 | 0 | 0 | 0 | 45 | 0 | 0 |
| 38 +- 4 ms | 33.37 ms by the clock, 3 buffers | 26.19 | 6.85 | 47.19 | 38.15 | 0.01 | 0 | 32 | 13 | 0 | 0 |
| 38 +- 4 ms | 2 vblanks at least, 3 buffers | 26.19 | 6.85 | 46.21 | 38.15 | 0 | 0 | 32 | 13 | 0 | 0 |
| 38 +- 4 ms | 2 vblanks at least, 2 buffers (control) | 19.98 | 0 | 50.01 | 38.15 | 0 | 0 | 0 | 45 | 0 | 0 |
| 26 ms and 60 ms every 16th | no waiting (tears) | 35.38 | 4.23 | 28.12 | 28.12 | 0 | 0 | 0 | 0 | 0 | 0 |
| 26 ms and 60 ms every 16th | next vblank, 2 buffers | 28.1 | 4.15 | 35.41 | 28.12 | 0 | 0 | 42 | 0 | 3 | 0 |
| 26 ms and 60 ms every 16th | 2 vblanks at least, 2 buffers | 28.1 | 4.15 | 35.41 | 28.12 | 0 | 0 | 42 | 0 | 3 | 0 |
| 26 ms and 60 ms every 16th | 33.37 ms by the clock, 3 buffers | 29.32 | 4.35 | 43.07 | 28.16 | 0.23 | 4 | 38 | 0 | 3 | 0 |
| 26 ms and 60 ms every 16th | 2 vblanks at least, 3 buffers | 29.97 | 0 | 62.14 | 28.12 | 0 | 0 | 45 | 0 | 0 | 0 |
| 26 ms and 60 ms every 16th | 2 vblanks at least, 2 buffers (control) | 28.1 | 4.15 | 35.41 | 28.12 | 0 | 0 | 42 | 0 | 3 | 0 |

runs differ at most 0.0 % (12 +- 2 ms,40 ms by the clock, 3 buffers (PAL))

| step ms | picture ms | how | game speed % | pictures/s | most steps |
|---|---|---|---|---|---|
| 3 | 8 | a picture after every step | 100 | 59.94 | 1 |
| 3 | 8 | 2 steps a picture | 100 | 29.97 | 2 |
| 3 | 8 | steps by the clock, 1 to 4, 30 pictures at most | 100 | 29.97 | 3 |
| 3 | 8 | 1 step of double length a picture | 100 | 29.97 | 1 |
| 4 | 14 | a picture after every step | 92.5 | 55.47 | 1 |
| 4 | 14 | 2 steps a picture | 100 | 29.97 | 2 |
| 4 | 14 | steps by the clock, 1 to 4, 30 pictures at most | 100 | 29.97 | 3 |
| 4 | 14 | 1 step of double length a picture | 100 | 29.97 | 1 |
| 6 | 18 | a picture after every step | 70.3 | 42.15 | 1 |
| 6 | 18 | 2 steps a picture | 100 | 29.97 | 2 |
| 6 | 18 | steps by the clock, 1 to 4, 30 pictures at most | 98.4 | 29.97 | 2.5 |
| 6 | 18 | 1 step of double length a picture | 100 | 29.97 | 1 |
| 10 | 12 | a picture after every step | 75.8 | 45.41 | 1 |
| 10 | 12 | 2 steps a picture | 100 | 29.97 | 2 |
| 10 | 12 | steps by the clock, 1 to 4, 30 pictures at most | 98.4 | 29.97 | 3 |
| 10 | 12 | 1 step of double length a picture | 100 | 29.97 | 1 |
| 14 | 20 | a picture after every step | 49.2 | 29.49 | 1 |
| 14 | 20 | 2 steps a picture | 70.2 | 21.03 | 2 |
| 14 | 20 | steps by the clock, 1 to 4, 30 pictures at most | 88.1 | 13.21 | 4 |
| 14 | 20 | 1 step of double length a picture | 98.4 | 29.49 | 1 |

runs differ at most 0.0 % (6,18,steps by the clock, 1 to 4, 30 pictures at most)

| loading | real ms | guest ms | screens drawn |
|---|---|---|---|
| virtual time runs free | 1616.3 | 1735.4 | 104 |
| idle time waits for the clock | 2304.4 | 1735.4 | 104 |
| virtual time follows the clock | 2573.2 | 2569.6 | 154 |
| virtual time runs free (control) | 1616.4 | 1735.4 | 104 |

runs differ at most 0.0 % (virtual time runs free (control))

| ahead ms | at the first frame | 30 frames ms | longest ms | shortest ms |
|---|---|---|---|---|
| 0 | as it is | 1001 | 33.4 | 33.4 |
| 400 | as it is | 1401 | 433.4 | 33.4 |
| 400 | clocks set equal | 1001 | 33.4 | 33.4 |
| -400 | as it is | 601 | 33.4 | 10 |
| -400 | clocks set equal | 1001 | 33.4 | 33.4 |

runs differ at most 0.0 % (400,clocks set equal)
