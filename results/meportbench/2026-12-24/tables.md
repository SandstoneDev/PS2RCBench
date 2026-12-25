# MEPORTBENCH, 2026-12-24: all rows, mean of two runs

| job | main CPU ms | ME ms | ME against main | ME, output uncached ms | start to finish ms | main CPU's part, us |
|---|---|---|---|---|---|---|
| meshes to GE vertices | 1.595 | 1.656 | +3.8 % | 1.241 | 1.743 | 7.2 |
| transform (FPU) | 3.649 | 3.681 | +0.9 % | 3.519 | 3.750 | 7.1 |
| texture 256x256 GS order | 1.076 | 1.101 | +2.3 % | 0.935 | 1.169 | 7.2 |
| sound 24 voices | 3.947 | 3.926 | -0.5 % | 3.905 | 3.999 | 7.1 |
| unpack 128 KB | 3.969 | 4.007 | +0.9 % | 19.019 | 4.105 | 7.1 |
| checksum 128 KB | 0.753 | 0.842 | +11.8 % | 0.847 | 0.870 | 7.0 |
| copy 256 KB | 2.633 | 2.714 | +3.1 % | 2.480 | 2.777 | 7.1 |
| transform (VFPU) | 2.379 | - | - | - | - | - |

| meshes | caches | main CPU does it, us | main CPU's part, us | push to done, us | saved main CPU time | then reading its own 8 KB, us |
|---|---|---|---|---|---|---|
| 1 | whole caches | 12.0 | 32.6 | 54.2 | +172.0 % | 26.3 |
| 1 | ranges | 12.7 | 4.9 | 17.7 | -61.6 % | 3.6 |
| 1 | ranges and uncached output | 12.6 | 4.2 | 15.7 | -67.1 % | 3.4 |
| 1 | input never changes | 15.3 | 0.6 | 8.5 | -95.9 % | 3.2 |
| 2 | whole caches | 24.3 | 36.7 | 71.0 | +51.0 % | 25.6 |
| 2 | ranges | 23.8 | 7.2 | 30.9 | -69.8 % | 3.4 |
| 2 | ranges and uncached output | 23.6 | 7.3 | 28.7 | -68.8 % | 3.6 |
| 2 | input never changes | 30.9 | 0.6 | 14.1 | -98.0 % | 3.4 |
| 4 | whole caches | 47.0 | 45.9 | 105.5 | -2.2 % | 25.4 |
| 4 | ranges | 46.9 | 13.4 | 58.4 | -71.5 % | 3.6 |
| 4 | ranges and uncached output | 47.5 | 13.8 | 53.8 | -70.9 % | 3.6 |
| 4 | input never changes | 60.9 | 0.8 | 26.0 | -98.8 % | 3.0 |
| 16 | whole caches | 237.4 | 65.8 | 274.6 | -72.3 % | 25.2 |
| 16 | ranges | 237.4 | 49.8 | 248.7 | -79.0 % | 26.2 |
| 16 | ranges and uncached output | 237.4 | 49.8 | 206.0 | -79.0 % | 29.2 |
| 16 | input never changes | 239.7 | 1.1 | 97.6 | -99.6 % | 3.2 |
| 128 | whole caches | 1788.4 | 63.6 | 1686.6 | -96.4 % | 25.5 |
| 128 | ranges | 1788.8 | 87.7 | 1780.6 | -95.1 % | 23.7 |
| 128 | ranges and uncached output | 1788.3 | 87.8 | 1320.3 | -95.1 % | 22.4 |
| 128 | input never changes | 1776.3 | 1.1 | 1191.1 | -99.9 % | 3.3 |

| main CPU's code | ME's code | how | main CPU alone ms | this ms | times faster | main CPU busy ms | units by the ME |
|---|---|---|---|---|---|---|---|
| meshes to GE vertices | meshes to GE vertices | main CPU alone | 1.622 | 1.624 | 1.00 | 1.624 | 0 |
| meshes to GE vertices | meshes to GE vertices | ME alone | 1.623 | 1.276 | 1.27 | 0.007 | 128 |
| meshes to GE vertices | meshes to GE vertices | ME: queue of 128 jobs | 1.623 | 1.306 | 1.24 | 0.061 | 128 |
| meshes to GE vertices | meshes to GE vertices | half and half | 1.623 | 1.058 | 1.53 | 1.053 | 64 |
| meshes to GE vertices | meshes to GE vertices | meet in the middle | 1.623 | 0.972 | 1.67 | 0.967 | 74 |
| transform (FPU) | transform (FPU) | main CPU alone | 3.718 | 3.717 | 1.00 | 3.716 | 0 |
| transform (FPU) | transform (FPU) | ME alone | 3.719 | 3.594 | 1.03 | 0.007 | 128 |
| transform (FPU) | transform (FPU) | half and half | 3.733 | 1.916 | 1.95 | 1.911 | 64 |
| transform (FPU) | transform (FPU) | meet in the middle | 3.717 | 1.916 | 1.94 | 1.911 | 67 |
| transform (VFPU) | transform (FPU) | main CPU alone | 2.427 | 2.427 | 1.00 | 2.427 | 0 |
| transform (VFPU) | transform (FPU) | ME alone | 2.428 | 3.572 | 0.68 | 0.007 | 128 |
| transform (VFPU) | transform (FPU) | half and half | 2.428 | 1.820 | 1.33 | 1.269 | 64 |
| transform (VFPU) | transform (FPU) | meet in the middle | 2.428 | 1.517 | 1.60 | 1.512 | 53 |

| GE | ME | main CPU | main cycles a unit | slower than alone | ME cycles a unit | slower than alone | GE ms | slower than alone |
|---|---|---|---|---|---|---|---|---|
| - | nothing | nothing | 41601 | +0.0 % | - | - | - | - |
| - | nothing | meshes to GE vertices | 4618 | +0.0 % | - | - | - | - |
| - | nothing | transform (VFPU) | 6604 | +0.0 % | - | - | - | - |
| - | nothing | copy 256 KB | 14389 | +0.0 % | - | - | - | - |
| - | sound 24 voices | nothing | 41593 | -0.0 % | 322904 | +0.0 % | - | - |
| - | sound 24 voices | meshes to GE vertices | 4647 | +0.6 % | 323466 | +0.2 % | - | - |
| - | sound 24 voices | transform (VFPU) | 6620 | +0.2 % | 323059 | +0.0 % | - | - |
| - | sound 24 voices | copy 256 KB | 14590 | +1.4 % | 324288 | +0.4 % | - | - |
| - | meshes to GE vertices | nothing | 41615 | +0.0 % | 3095 | +0.0 % | - | - |
| - | meshes to GE vertices | meshes to GE vertices | 5462 | +18.3 % | 4285 | +38.5 % | - | - |
| - | meshes to GE vertices | transform (VFPU) | 6910 | +4.6 % | 3465 | +12.0 % | - | - |
| - | meshes to GE vertices | copy 256 KB | 20331 | +41.3 % | 5201 | +68.1 % | - | - |
| - | copy 256 KB | nothing | 41613 | +0.0 % | 13364 | +0.0 % | - | - |
| - | copy 256 KB | meshes to GE vertices | 5027 | +8.9 % | 14368 | +7.5 % | - | - |
| - | copy 256 KB | transform (VFPU) | 6689 | +1.3 % | 13659 | +2.2 % | - | - |
| - | copy 256 KB | copy 256 KB | 16185 | +12.5 % | 15091 | +12.9 % | - | - |
| draws | nothing | nothing | 41750 | +0.4 % | - | - | 33.67 | +0.0 % |
| draws | nothing | meshes to GE vertices | 5991 | +29.7 % | - | - | 53.08 | +57.6 % |
| draws | nothing | transform (VFPU) | 7228 | +9.4 % | - | - | 41.08 | +22.0 % |
| draws | nothing | copy 256 KB | 21739 | +51.1 % | - | - | 66.60 | +97.8 % |
| draws | sound 24 voices | nothing | 41736 | +0.3 % | 323822 | +0.3 % | 33.79 | +0.3 % |
| draws | sound 24 voices | meshes to GE vertices | 6045 | +30.9 % | 324084 | +0.4 % | 53.82 | +59.8 % |
| draws | sound 24 voices | transform (VFPU) | 7258 | +9.9 % | 323954 | +0.3 % | 41.50 | +23.2 % |
| draws | sound 24 voices | copy 256 KB | 22076 | +53.4 % | 324029 | +0.3 % | 67.60 | +100.8 % |
| draws | meshes to GE vertices | nothing | 41751 | +0.4 % | 4318 | +39.5 % | 38.20 | +13.5 % |
| draws | meshes to GE vertices | meshes to GE vertices | 7516 | +62.8 % | 4970 | +60.6 % | 76.33 | +126.7 % |
| draws | meshes to GE vertices | transform (VFPU) | 7970 | +20.7 % | 4744 | +53.3 % | 53.64 | +59.3 % |
| draws | meshes to GE vertices | copy 256 KB | 31614 | +119.7 % | 5152 | +66.5 % | 96.99 | +188.0 % |
| draws | copy 256 KB | nothing | 41754 | +0.4 % | 15667 | +17.2 % | 39.21 | +16.4 % |
| draws | copy 256 KB | meshes to GE vertices | 7054 | +52.8 % | 15795 | +18.2 % | 73.27 | +117.6 % |
| draws | copy 256 KB | transform (VFPU) | 7804 | +18.2 % | 15416 | +15.4 % | 51.77 | +53.7 % |
| draws | copy 256 KB | copy 256 KB | 30082 | +109.1 % | 16108 | +20.5 % | 92.85 | +175.7 % |

largest difference between the runs: J 2.0 % (meshes to GE vertices, 98304), Q 10.1 % (4, input never changes), S 2.5 % (transform (FPU), transform (FPU), ME alone), T 0.4 % (draws, copy 256 KB, copy 256 KB)
