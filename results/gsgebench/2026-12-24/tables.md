2 run(s). CPU: cycles at 333 MHz per item (texel, colour, vertex, mesh), the empty pass subtracted.

### tex 64x64

| source | variant | mode | cycles / item | us / call | vs control | rounds min-max | stall | I-miss | D-miss | D-writeback / item | A-C | runs differ |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| T8 linear | byte by byte | cold | 15.99 | 196.7 | +379.0 % | 15.96-17.55 | 11 % | 0.0000 | 0.0322 | 0.0161 | 0.53 % | 0.07 % |
| T8 linear | words | cold | 3.30 | 40.6 | -0.5 % | 3.28-3.33 | 61 % | 0.0000 | 0.0325 | 0.0161 | 0.10 % | 0.15 % |
| T8 linear | vfpu | cold | 1.65 | 20.3 | -50.4 % | 1.61-1.70 | 58 % | 0.0000 | 0.0166 | 0.0161 | 0.12 % | 2.14 % |
| T8 from GS order | two passes | cold | 24.81 | 305.2 | -0.1 % | 24.77-24.86 | 13 % | 0.0000 | 0.0479 | 0.0317 | 0.12 % | 0.01 % |
| T8 from GS order | table | cold | 8.93 | 109.9 | -64.0 % | 8.91-8.98 | 29 % | 0.0000 | 0.0388 | 0.0171 | 0.11 % | 0.10 % |
| T8 from GS order | words | cold | 5.56 | 68.4 | -77.6 % | 5.54-5.61 | 40 % | 0.0000 | 0.0332 | 0.0168 | 0.14 % | 0.11 % |

### tex 128x128

| source | variant | mode | cycles / item | us / call | vs control | rounds min-max | stall | I-miss | D-miss | D-writeback / item | A-C | runs differ |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| T8 linear | byte by byte | cold | 15.92 | 783.2 | +366.7 % | 15.90-16.95 | 11 % | 0.0000 | 0.0317 | 0.0157 | 0.40 % | 0.04 % |
| T8 linear | words | cold | 3.40 | 167.1 | -0.1 % | 3.39-3.40 | 63 % | 0.0000 | 0.0317 | 0.0157 | 0.26 % | 0.35 % |
| T8 linear | vfpu | cold | 1.80 | 88.5 | -47.1 % | 1.78-1.81 | 63 % | 0.0000 | 0.0161 | 0.0157 | 0.14 % | 0.11 % |
| T8 from GS order | two passes | cold | 25.73 | 1266.2 | +0.0 % | 25.71-26.60 | 17 % | 0.0001 | 0.0629 | 0.0314 | 0.09 % | 0.10 % |
| T8 from GS order | table | cold | 8.52 | 419.1 | -66.9 % | 8.49-8.84 | 26 % | 0.0001 | 0.0330 | 0.0157 | 0.12 % | 0.09 % |
| T8 from GS order | words | cold | 5.50 | 270.5 | -78.6 % | 5.48-5.51 | 40 % | 0.0000 | 0.0321 | 0.0161 | 0.03 % | 0.04 % |

### tex 256x256

| source | variant | mode | cycles / item | us / call | vs control | rounds min-max | stall | I-miss | D-miss | D-writeback / item | A-C | runs differ |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| T8 linear | byte by byte | cold | 15.91 | 3130.6 | +359.3 % | 15.90-16.13 | 12 % | 0.0000 | 0.0314 | 0.0157 | 0.15 % | 0.00 % |
| T8 linear | words | cold | 3.46 | 680.2 | -0.1 % | 3.45-3.46 | 64 % | 0.0000 | 0.0314 | 0.0157 | 0.18 % | 0.06 % |
| T8 linear | vfpu | cold | 1.79 | 352.9 | -48.1 % | 1.79-1.92 | 64 % | 0.0000 | 0.0157 | 0.0157 | 0.04 % | 0.00 % |
| T8 from GS order | two passes | cold | 25.88 | 5094.1 | -0.0 % | 25.67-25.91 | 17 % | 0.0018 | 0.0634 | 0.0316 | 0.07 % | 0.02 % |
| T8 from GS order | table | cold | 8.46 | 1665.2 | -67.1 % | 8.46-8.68 | 25 % | 0.0000 | 0.0319 | 0.0157 | 0.84 % | 0.02 % |
| T8 from GS order | words | cold | 5.52 | 1086.7 | -78.7 % | 5.51-5.73 | 41 % | 0.0000 | 0.0318 | 0.0159 | 0.10 % | 0.09 % |

### tex 128x128

| source | variant | mode | cycles / item | us / call | vs control | rounds min-max | stall | I-miss | D-miss | D-writeback / item | A-C | runs differ |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| T4 linear | words | cold | 1.65 | 81.0 | -0.1 % | 1.64-2.02 | 61 % | 0.0000 | 0.0161 | 0.0079 | 0.57 % | 0.49 % |
| T4 linear | vfpu | cold | 0.83 | 40.9 | -49.7 % | 0.82-0.84 | 59 % | 0.0000 | 0.0082 | 0.0079 | 0.52 % | 0.60 % |
| T4 from GS order | table | cold | 18.12 | 891.6 | +997.5 % | 18.11-18.15 | 6 % | 0.0000 | 0.0175 | 0.0079 | 0.39 % | 0.01 % |

### tex 256x256

| source | variant | mode | cycles / item | us / call | vs control | rounds min-max | stall | I-miss | D-miss | D-writeback / item | A-C | runs differ |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| T4 linear | words | cold | 1.72 | 339.3 | -0.1 % | 1.72-1.73 | 63 % | 0.0000 | 0.0157 | 0.0078 | 0.03 % | 0.12 % |
| T4 linear | vfpu | cold | 0.93 | 182.0 | -46.4 % | 0.92-0.93 | 65 % | 0.0000 | 0.0079 | 0.0078 | 0.23 % | 0.00 % |
| T4 from GS order | table | cold | 18.27 | 3595.4 | +958.8 % | 18.26-18.52 | 6 % | 0.0000 | 0.0202 | 0.0078 | 0.06 % | 0.01 % |

### tex 128x128

| source | variant | mode | cycles / item | us / call | vs control | rounds min-max | stall | I-miss | D-miss | D-writeback / item | A-C | runs differ |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| CT32 | 8888 | cold | 20.30 | 998.7 | -0.0 % | 20.26-20.31 | 39 % | 0.0000 | 0.1254 | 0.0626 | 0.09 % | 0.04 % |
| CT32 | 5551 | cold | 24.02 | 1181.7 | +18.3 % | 23.99-24.05 | 25 % | 0.0000 | 0.0941 | 0.0314 | 2.64 % noisy | 0.01 % |

### clut 256 colours

| source | variant | mode | cycles / item | us / call | vs control | rounds min-max | stall | I-miss | D-miss | D-writeback / item | A-C | runs differ |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 256 colours | 8888 | cold | 20.89 | 16.1 | -0.4 % | 20.62-21.21 | 40 % | 0.0000 | 0.1250 | 0.0625 | 0.75 % | 1.66 % |
| 256 colours | 4444 | cold | 23.58 | 18.1 | +12.0 % | 23.34-24.00 | 26 % | 0.0000 | 0.0977 | 0.0352 | 0.90 % | 0.21 % |
| 256 colours | 5551 | cold | 23.38 | 18.0 | +10.9 % | 22.97-23.90 | 26 % | 0.0000 | 0.0938 | 0.0312 | 0.54 % | 1.58 % |

### mesh convert, strips of 64

| source | variant | mode | cycles / item | us / call | vs control | rounds min-max | stall | I-miss | D-miss | D-writeback / item | A-C | runs differ |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| convert | 16 bytes | cold | 80.54 | 1981.3 | +22.4 % | 80.45-82.22 | 48 % | 0.0003 | 0.5027 | 0.2502 | 0.10 % | 0.03 % |
| convert | 12 bytes | cold | 65.80 | 1618.7 | -0.0 % | 65.78-67.43 | 47 % | 0.0003 | 0.4392 | 0.1877 | 0.02 % | 0.00 % |
| convert | list | cold | 151.29 | 3721.9 | +129.9 % | 151.21-151.36 | 36 % | 0.0003 | 0.7986 | 0.5471 | 0.03 % | 0.07 % |
| convert | degenerate | cold | 71.08 | 1748.6 | +8.0 % | 71.01-72.71 | 43 % | 0.0003 | 0.4392 | 0.1877 | 0.05 % | 0.07 % |

### mesh convert, strips of 32

| source | variant | mode | cycles / item | us / call | vs control | rounds min-max | stall | I-miss | D-miss | D-writeback / item | A-C | runs differ |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| convert | 16 bytes | cold | 80.71 | 1985.6 | +22.6 % | 80.34-82.02 | 48 % | 0.0022 | 0.5019 | 0.2509 | 0.07 % | 0.73 % |
| convert | 12 bytes | cold | 65.82 | 1619.2 | +0.0 % | 65.78-67.37 | 47 % | 0.0003 | 0.4392 | 0.1877 | 0.12 % | 0.02 % |
| convert | list | cold | 150.04 | 3691.0 | +127.8 % | 148.30-150.23 | 37 % | 0.0137 | 0.7884 | 0.5342 | 0.09 % | 0.01 % |
| convert | degenerate | cold | 72.66 | 1787.4 | +10.4 % | 72.54-74.25 | 43 % | 0.0003 | 0.4548 | 0.2034 | 0.05 % | 0.05 % |

### mesh convert, strips of 16

| source | variant | mode | cycles / item | us / call | vs control | rounds min-max | stall | I-miss | D-miss | D-writeback / item | A-C | runs differ |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| convert | 16 bytes | cold | 80.43 | 1978.6 | +22.5 % | 80.37-82.00 | 48 % | 0.0003 | 0.5007 | 0.2502 | 0.02 % | 0.01 % |
| convert | 12 bytes | cold | 65.68 | 1615.6 | -0.1 % | 65.64-65.72 | 47 % | 0.0003 | 0.4382 | 0.1877 | 0.15 % | 0.04 % |
| convert | list | cold | 141.06 | 3470.2 | +114.8 % | 140.94-142.80 | 37 % | 0.0003 | 0.7512 | 0.5002 | 0.04 % | 0.05 % |
| convert | degenerate | cold | 75.19 | 1849.8 | +14.5 % | 75.02-76.86 | 43 % | 0.0003 | 0.4695 | 0.2190 | 0.05 % | 0.01 % |

### mesh convert, strips of 8

| source | variant | mode | cycles / item | us / call | vs control | rounds min-max | stall | I-miss | D-miss | D-writeback / item | A-C | runs differ |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| convert | 16 bytes | cold | 80.44 | 1978.9 | +22.6 % | 80.40-82.19 | 48 % | 0.0003 | 0.5007 | 0.2502 | 0.02 % | 0.03 % |
| convert | 12 bytes | cold | 65.65 | 1615.1 | -0.0 % | 65.58-66.73 | 47 % | 0.0003 | 0.4382 | 0.1877 | 0.02 % | 0.03 % |
| convert | list | cold | 122.68 | 3018.0 | +86.8 % | 122.56-124.51 | 37 % | 0.0003 | 0.6731 | 0.4221 | 0.07 % | 0.02 % |
| convert | degenerate | cold | 79.35 | 1952.1 | +20.8 % | 79.30-79.41 | 42 % | 0.0003 | 0.4851 | 0.2346 | 0.05 % | 0.04 % |

### frame 128 meshes

| source | variant | mode | cycles / item | us / call | vs control | rounds min-max | stall | I-miss | D-miss | D-writeback / item | A-C | runs differ |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 128 meshes | convert every frame | cold | 5155.98 | 1981.9 | -0.0 % | 5153.48-5164.99 | 41 % | 0.0547 | 30.1406 | 13.3438 | 0.03 % | 0.03 % |
| 128 meshes | cached vertices | cold | 1390.92 | 534.6 | -73.0 % | 1389.23-1391.88 | 41 % | 0.0273 | 10.0859 | 1.2812 | 0.12 % | 0.08 % |
| 128 meshes | cached list | cold | 252.74 | 97.2 | -95.1 % | 249.90-255.83 | 52 % | 0.0273 | 1.7656 | 0.9609 | 0.04 % | 0.58 % |
| 128 meshes | lookup + cached list | cold | 301.14 | 115.8 | -94.2 % | 299.94-303.88 | 52 % | 0.0273 | 2.1406 | 0.9609 | 0.10 % | 0.03 % |
| 128 meshes | lookup + checksum | cold | 2256.18 | 867.2 | -56.3 % | 2255.05-2299.20 | 47 % | 0.0273 | 18.6953 | 0.9688 | 0.05 % | 0.02 % |

### frame 128 meshes

| source | variant | mode | cycles / item | us / call | vs control | rounds min-max | stall | I-miss | D-miss | D-writeback / item | A-C | runs differ |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 128 meshes | convert every frame | hot | 5179.43 | 1990.9 | -0.0 % | 5161.74-5182.02 | 41 % | 0.2129 | 30.2300 | 13.4072 | 0.06 % | 0.01 % |
| 128 meshes | cached vertices | hot | 1322.19 | 508.2 | -74.5 % | 1321.05-1353.23 | 38 % | 0.0020 | 9.1504 | 1.3008 | 0.02 % | 0.01 % |
| 128 meshes | cached list | hot | 142.44 | 54.8 | -97.2 % | 141.77-143.36 | 15 % | 0.0000 | 0.1504 | 0.9727 | 0.01 % | 0.80 % |
| 128 meshes | lookup + cached list | hot | 197.44 | 75.9 | -96.2 % | 196.96-220.87 | 27 % | 0.0020 | 0.6660 | 0.9727 | 0.02 % | 0.24 % |
| 128 meshes | lookup + checksum | hot | 2266.10 | 871.1 | -56.3 % | 2259.70-2292.91 | 47 % | 0.0020 | 18.6895 | 0.9883 | 0.04 % | 0.04 % |

### GE: 128 meshes, strips of 64

| variant | vertices a strip | us / pass | vs control | rounds min-max | pixels | control's pixels | A-C | runs differ |
|---|---|---|---|---|---|---|---|---|
| strips 16 bytes | 64 | 811.0 | -0.1 % | 809.8-811.9 | 48000 | 48000 | 0.02 % | 0.19 % |
| strips 12 bytes | 64 | 810.9 | -0.1 % | 810.0-812.0 | 48000 | 48000 | 0.05 % | 0.14 % |
| one list 12 bytes | 64 | 1169.2 | +44.0 % | 1165.4-1171.1 | 48000 | 48000 | 0.03 % | 0.06 % |
| degenerate strip 12 bytes | 64 | 811.8 | +0.0 % | 810.0-819.1 | 48000 | 48000 | 0.02 % | 0.02 % |

### GE: 128 meshes, strips of 32

| variant | vertices a strip | us / pass | vs control | rounds min-max | pixels | control's pixels | A-C | runs differ |
|---|---|---|---|---|---|---|---|---|
| strips 16 bytes | 32 | 529.9 | +0.7 % | 526.2-534.0 | 43008 | 43008 | 0.02 % | 1.31 % |
| strips 12 bytes | 32 | 526.4 | +0.1 % | 525.9-527.2 | 43008 | 43008 | 0.02 % | 0.17 % |
| one list 12 bytes | 32 | 1120.8 | +113.0 % | 1117.9-1123.4 | 43008 | 43008 | 0.05 % | 0.44 % |
| degenerate strip 12 bytes | 32 | 532.3 | +1.1 % | 531.4-539.2 | 43008 | 43008 | 0.14 % | 0.02 % |

### GE: 128 meshes, strips of 16

| variant | vertices a strip | us / pass | vs control | rounds min-max | pixels | control's pixels | A-C | runs differ |
|---|---|---|---|---|---|---|---|---|
| strips 16 bytes | 16 | 500.1 | +20.2 % | 499.8-510.2 | 42240 | 42240 | 0.06 % | 0.02 % |
| strips 12 bytes | 16 | 416.2 | +0.0 % | 415.6-426.1 | 42240 | 42240 | 0.06 % | 0.06 % |
| one list 12 bytes | 16 | 1046.2 | +151.3 % | 1043.6-1049.2 | 42240 | 42240 | 0.06 % | 0.45 % |
| degenerate strip 12 bytes | 16 | 444.4 | +6.8 % | 444.0-453.8 | 42240 | 42240 | 0.00 % | 0.03 % |

### GE: 128 meshes, strips of 8

| variant | vertices a strip | us / pass | vs control | rounds min-max | pixels | control's pixels | A-C | runs differ |
|---|---|---|---|---|---|---|---|---|
| strips 16 bytes | 8 | 601.5 | +19.6 % | 596.5-606.9 | 31616 | 31616 | 1.52 % noisy | 1.64 % |
| strips 12 bytes | 8 | 503.0 | +0.0 % | 502.5-513.0 | 31616 | 31616 | 0.05 % | 0.00 % |
| one list 12 bytes | 8 | 898.3 | +78.7 % | 895.2-902.6 | 31616 | 31616 | 1.42 % noisy | 0.63 % |
| degenerate strip 12 bytes | 8 | 488.1 | -2.9 % | 488.0-497.4 | 31616 | 31616 | 0.02 % | 0.00 % |

### GE: frame commands, 32 bit

| variant | vertices a strip | us / pass | vs control | rounds min-max | pixels | control's pixels | A-C | runs differ |
|---|---|---|---|---|---|---|---|---|
| inline | 16 | 416.1 | -0.0 % | 415.9-426.4 | 42240 | 42240 | 0.03 % | 0.06 % |
| CALL per mesh | 16 | 452.6 | +8.8 % | 452.2-453.0 | 42240 | 42240 | 0.03 % | 0.00 % |

### GE: full screen, 32 bit

| variant | pixels a column | us / pass | vs control | rounds min-max | pixels | control's pixels | A-C | runs differ |
|---|---|---|---|---|---|---|---|---|
| flat colour | 480 | 410.1 | -93.6 % | 407.5-410.4 | 130560 | 130560 | 0.00 % | 0.00 % |
| copy | 480 | 6449.3 | +0.0 % | 6448.9-6449.6 | 130560 | 130560 | 0.01 % | 0.00 % |
| copy | 128 | 1190.7 | -81.5 % | 1189.1-1192.2 | 130560 | 130560 | 0.01 % | 0.22 % |
| copy | 64 | 1202.5 | -81.4 % | 1200.9-1204.1 | 130560 | 130560 | 0.06 % | 0.23 % |
| copy | 32 | 1071.2 | -83.4 % | 1069.4-1072.8 | 130560 | 130560 | 0.00 % | 0.27 % |
| copy | 16 | 1135.6 | -82.4 % | 1133.8-1137.6 | 130560 | 130560 | 0.00 % | 0.24 % |
| copy bilinear | 480 | 7276.5 | +12.8 % | 7274.8-7278.8 | 130560 | 130560 | 0.00 % | 0.04 % |
| copy bilinear | 32 | 1158.2 | -82.0 % | 1156.4-1159.8 | 130560 | 130560 | 0.00 % | 0.18 % |
| add bilinear | 32 | 1158.2 | -82.0 % | 1156.5-1160.0 | 130560 | 130560 | 0.00 % | 0.24 % |
| to half size | 480 | 3050.1 | -52.7 % | 3048.5-3052.1 | 32640 | 130560 | 0.00 % | 0.10 % |
| to half size | 32 | 846.4 | -86.9 % | 843.8-852.5 | 32640 | 130560 | 0.01 % | 0.00 % |
| add from half size | 480 | 3651.9 | -43.4 % | 3649.9-3653.9 | 130560 | 130560 | 0.01 % | 0.10 % |
| add from half size | 32 | 554.5 | -91.4 % | 554.2-554.9 | 130560 | 130560 | 0.00 % | 0.04 % |

### GE: full screen, 16 bit

| variant | pixels a column | us / pass | vs control | rounds min-max | pixels | control's pixels | A-C | runs differ |
|---|---|---|---|---|---|---|---|---|
| flat colour | 480 | 273.4 | -91.7 % | 270.8-273.6 | 65280 | 65280 | 0.10 % | 0.04 % |
| copy | 480 | 3283.2 | +0.0 % | 3281.2-3285.2 | 65280 | 65280 | 0.01 % | 0.10 % |
| copy | 128 | 678.2 | -79.3 % | 675.4-678.5 | 65280 | 65280 | 0.02 % | 0.04 % |
| copy | 64 | 625.2 | -81.0 % | 622.5-625.8 | 65280 | 65280 | 0.07 % | 0.00 % |
| copy | 32 | 656.5 | -80.0 % | 653.4-663.1 | 65280 | 65280 | 0.01 % | 0.00 % |
| copy | 16 | 694.1 | -78.9 % | 691.2-694.5 | 65280 | 65280 | 0.11 % | 0.05 % |
| copy bilinear | 480 | 3647.1 | +11.1 % | 3646.8-3650.8 | 65280 | 65280 | 0.10 % | 0.00 % |
| copy bilinear | 32 | 744.8 | -77.3 % | 742.2-745.2 | 65280 | 65280 | 0.08 % | 0.10 % |
| add bilinear | 32 | 745.2 | -77.3 % | 742.6-749.4 | 65279 | 65280 | 0.00 % | 0.00 % |
| to half size | 480 | 1512.4 | -53.9 % | 1511.8-1514.5 | 16320 | 65280 | 0.00 % | 0.06 % |
| to half size | 32 | 537.8 | -83.6 % | 535.0-538.1 | 16320 | 65280 | 0.02 % | 0.02 % |
| add from half size | 480 | 3747.5 | +14.2 % | 3746.6-3753.6 | 65279 | 65280 | 0.02 % | 0.00 % |
| add from half size | 32 | 561.2 | -82.9 % | 557.4-562.2 | 65279 | 65280 | 0.01 % | 0.09 % |
