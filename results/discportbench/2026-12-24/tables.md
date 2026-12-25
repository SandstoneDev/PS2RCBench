# DISCPORTBENCH b3, 2026-12-24: all rows, mean of three runs

| requests | how | ms a read | median | 90 % | most | files opened |
|---|---|---|---|---|---|---|
| mostly 6 files | files, opened for every read | 18.77 | 18.78 | 19.23 | 19.98 | 100 |
| mostly 6 files | files, 4 stay open | 10.82 | 3.77 | 19.15 | 19.56 | 49 |
| mostly 6 files | files, 8 stay open | 7.68 | 3.26 | 19.06 | 19.5 | 29 |
| mostly 6 files | files, as many open as go | 7.53 | 3.26 | 19.06 | 19.52 | 28 |
| mostly 6 files | one image | 4.49 | 4.62 | 5.34 | 14.93 | 0 |
| mostly 6 files | files, opened for every read (control) | 18.77 | 18.77 | 19.28 | 20.23 | 100 |
| all files alike | files, opened for every read | 18.87 | 18.88 | 19.31 | 19.74 | 100 |
| all files alike | files, 4 stay open | 18.1 | 18.9 | 19.35 | 19.75 | 95 |
| all files alike | files, 8 stay open | 17.63 | 18.88 | 19.37 | 19.73 | 92 |
| all files alike | files, as many open as go | 17.16 | 18.88 | 19.36 | 19.71 | 89 |
| all files alike | one image | 4.99 | 4.91 | 6.31 | 9.06 | 0 |
| all files alike | files, opened for every read (control) | 18.88 | 18.9 | 19.34 | 20.29 | 100 |

runs differ at most 0.2 % (all files alike,files, 8 stay open)

| 32 KB reads | within MB | ms median | 90 % | most | seek us |
|---|---|---|---|---|---|
| anywhere | 4 | 3.17 | 3.64 | 3.88 | 20 |
| anywhere | 32 | 3.75 | 5.15 | 5.75 | 20 |
| anywhere | 128 | 4.97 | 6.12 | 8.89 | 20 |
| anywhere | 256 | 5.01 | 5.71 | 7.95 | 20 |
| start and end in turn | 256 | 4.91 | 5.41 | 5.93 | 20.33 |
| anywhere (control) | 4 | 3.17 | 3.6 | 4.78 | 20 |

runs differ at most 0.0 % (start and end in turn,256)

| KB a read | how | us a read | MiB/s |
|---|---|---|---|
| 2 | to a 64-byte line | 203.67 | 9.59 |
| 2 | 16 bytes off | 238.03 | 8.21 |
| 2 | 16 bytes off, through an aligned buffer | 218.97 | 8.92 |
| 2 | 64 KB read-ahead, 16 bytes off | 142.4 | 13.72 |
| 2 | to a 64-byte line (control) | 203.63 | 9.59 |
| 4 | to a 64-byte line | 362.87 | 10.77 |
| 4 | 16 bytes off | 396.8 | 9.84 |
| 4 | 16 bytes off, through an aligned buffer | 404 | 9.67 |
| 4 | 64 KB read-ahead, 16 bytes off | 282.27 | 13.84 |
| 4 | to a 64-byte line (control) | 363.37 | 10.75 |
| 8 | to a 64-byte line | 683.77 | 11.43 |
| 8 | 16 bytes off | 715.47 | 10.92 |
| 8 | 16 bytes off, through an aligned buffer | 766.43 | 10.2 |
| 8 | 64 KB read-ahead, 16 bytes off | 568.57 | 13.74 |
| 8 | to a 64-byte line (control) | 684.6 | 11.41 |
| 16 | to a 64-byte line | 1326.57 | 11.78 |
| 16 | 16 bytes off | 1351.87 | 11.56 |
| 16 | 16 bytes off, through an aligned buffer | 1512.83 | 10.33 |
| 16 | 64 KB read-ahead, 16 bytes off | 1199.5 | 13.03 |
| 16 | to a 64-byte line (control) | 1328.47 | 11.76 |
| 32 | to a 64-byte line | 2136.73 | 14.62 |
| 32 | 16 bytes off | 3432.7 | 9.1 |
| 32 | 16 bytes off, through an aligned buffer | 2501.7 | 12.49 |
| 32 | 64 KB read-ahead, 16 bytes off | 2388.23 | 13.09 |
| 32 | to a 64-byte line (control) | 2121.03 | 14.73 |
| 64 | to a 64-byte line | 4059.27 | 15.4 |
| 64 | 16 bytes off | 5548.07 | 11.27 |
| 64 | 16 bytes off, through an aligned buffer | 4790.47 | 13.04 |
| 64 | to a 64-byte line (control) | 4055.03 | 15.41 |
| 256 | to a 64-byte line | 15583.4 | 16.04 |
| 256 | 16 bytes off | 17183.7 | 14.55 |
| 256 | 16 bytes off, through an aligned buffer | 18750.2 | 13.34 |
| 256 | to a 64-byte line (control) | 15581.5 | 16.04 |

runs differ at most 0.5 % (2,16 bytes off)

| CPU work ms | how | picture ms median | 90 % | most | late pictures | pictures/s | data after ms median | most | asked | still busy |
|---|---|---|---|---|---|---|---|---|---|---|
| 20 | no loading | 20 | 20.01 | 20.01 | 0 | 29.97 | 0 | 0 | 0 | 0 |
| 20 | read by the game thread | 20.01 | 32.1 | 40.76 | 3 | 29.36 | 33.4 | 50 | 24 | 0 |
| 20 | reader thread below the game | 20.02 | 20.04 | 20.12 | 0 | 29.97 | 33.4 | 66.8 | 24 | 0 |
| 20 | reader thread above the game | 20.01 | 21.62 | 25.05 | 0 | 29.97 | 33.4 | 33.4 | 24 | 0 |
| 20 | reader above, 32 KB pieces | 20.01 | 22.79 | 26.28 | 0 | 29.97 | 33.4 | 33.4 | 24 | 0 |
| 20 | sceIoReadAsync | 20.02 | 20.06 | 20.16 | 0 | 29.97 | 33.4 | 66.8 | 24 | 0 |
| 20 | sceIoReadAsync, priority raised | 20.02 | 21.64 | 25.05 | 0 | 29.97 | 33.4 | 33.4 | 24 | 0 |
| 20 | reader above, a thread writes a log | 20.02 | 21.59 | 25.05 | 0 | 29.97 | 33.4 | 233.6 | 22 | 2 |
| 20 | reader above, the game thread writes a log | 20.01 | 21.97 | 40.88 | 5 | 28.96 | 33.4 | 33.4 | 24 | 0 |
| 20 | no loading (control) | 20.01 | 20.01 | 20.02 | 0 | 29.97 | 0 | 0 | 0 | 0 |
| 30 | no loading | 29.97 | 29.97 | 30.05 | 0 | 29.97 | 0 | 0 | 0 | 0 |
| 30 | read by the game thread | 29.97 | 42.1 | 50.81 | 24 | 25.54 | 50 | 66.7 | 24 | 0 |
| 30 | reader thread below the game | 30.01 | 30.01 | 30.08 | 0 | 29.97 | 100.07 | 189.07 | 22 | 2 |
| 30 | reader thread above the game | 29.97 | 31.58 | 35.09 | 1 | 29.76 | 33.4 | 50.07 | 24 | 0 |
| 30 | reader above, 32 KB pieces | 29.97 | 32.75 | 36.32 | 2 | 29.56 | 33.4 | 50.1 | 24 | 0 |
| 30 | sceIoReadAsync | 30.02 | 30.03 | 30.12 | 0 | 29.97 | 100 | 166.8 | 22 | 2 |
| 30 | sceIoReadAsync, priority raised | 29.97 | 31.59 | 35.11 | 1 | 29.76 | 33.4 | 50.03 | 24 | 0 |
| 30 | reader above, a thread writes a log | 30.01 | 31.55 | 35.1 | 1 | 29.76 | 33.4 | 100.1 | 24 | 0 |
| 30 | reader above, the game thread writes a log | 29.97 | 31.93 | 50.94 | 6 | 28.58 | 33.4 | 50.03 | 24 | 0 |
| 30 | no loading (control) | 29.96 | 29.96 | 29.97 | 0 | 29.97 | 0 | 0 | 0 | 0 |

runs differ at most 0.0 % (30,sceIoReadAsync, priority raised)
