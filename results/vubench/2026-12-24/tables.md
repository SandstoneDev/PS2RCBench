2 run(s). Cycles at 333 MHz; the empty call is subtracted.

### macro, hot

| kernel | variant | cycles / item | vs loc | spread of clones | stall | I-miss/call | D-miss/call | equal words | max ulp | A-C | runs differ |
|---|---|---|---|---|---|---|---|---|---|---|---|
| xform (vector) | ctx0 | 511.2 | +178.8 % | 0.1 % | 0 % | 0.00 | 0.00 | 64 of 64 | 0 | 0.00 % | 0.00 % |
| xform (vector) | ctx | 276.1 | +50.6 % | 0.1 % | 0 % | 0.00 | 0.00 | 64 of 64 | 0 | 0.04 % | 0.00 % |
| xform (vector) | loc | 183.3 | +0.0 % | 0.2 % | 0 % | 0.00 | 0.00 | 64 of 64 | 0 | 0.00 % | 0.04 % |
| xform (vector) | locca2 | 221.6 | +20.8 % | 0.2 % | 0 % | 0.00 | 0.00 | 64 of 64 | 0 | 0.00 % | 0.00 % |
| xform (vector) | vop | 48.5 | -73.5 % | 0.8 % | 0 % | 0.00 | 0.00 | 29 of 64 | 32 | 0.00 % | 0.00 % |
| xform (vector) | vopc | 58.9 | -67.9 % | 0.0 % | 0 % | 0.00 | 0.00 | 29 of 64 | 32 | 0.00 % | 0.00 % |
| xform (vector) | vidiom | 35.5 | -80.6 % | 1.1 % | 0 % | 0.00 | 0.00 | 31 of 64 | 32 | 0.00 % | 0.00 % |
| xform (vector) | native | 137.9 | -24.8 % | 0.0 % | 0 % | 0.00 | 0.00 | 64 of 64 | 0 | 0.00 % | 0.00 % |
| mmul (matrix product) | ctx0 | 2026.5 | +191.0 % | 0.1 % | 0 % | 0.09 | 0.00 | 64 of 64 | 0 | 0.00 % | 0.00 % |
| mmul (matrix product) | ctx | 1204.0 | +72.9 % | 0.1 % | 0 % | 0.09 | 0.00 | 64 of 64 | 0 | 0.00 % | 0.00 % |
| mmul (matrix product) | loc | 696.5 | +0.0 % | 0.3 % | 0 % | 0.00 | 0.00 | 64 of 64 | 0 | 0.00 % | 0.00 % |
| mmul (matrix product) | locca2 | 719.8 | +3.3 % | 0.3 % | 0 % | 0.00 | 0.00 | 64 of 64 | 0 | 0.00 % | 0.00 % |
| mmul (matrix product) | vop | 125.2 | -82.0 % | 0.0 % | 0 % | 0.00 | 0.00 | 8 of 64 | 16 | 0.00 % | 0.00 % |
| mmul (matrix product) | vopc | 176.8 | -74.6 % | 0.0 % | 0 % | 0.00 | 0.00 | 8 of 64 | 16 | 0.00 % | 0.00 % |
| mmul (matrix product) | vidiom | 73.2 | -89.5 % | 0.0 % | 0 % | 0.00 | 0.00 | 11 of 64 | 5 | 0.00 % | 0.00 % |
| mmul (matrix product) | native | 561.5 | -19.4 % | 0.3 % | 0 % | 0.00 | 0.00 | 64 of 64 | 0 | 0.00 % | 0.00 % |
| light (vertex) | ctx0 | 540.4 | +171.2 % | 0.1 % | 0 % | 0.00 | 0.00 | 32 of 32 | 0 | 0.00 % | 0.00 % |
| light (vertex) | ctx | 284.4 | +42.7 % | 0.3 % | 0 % | 0.00 | 0.00 | 32 of 32 | 0 | 0.00 % | 0.00 % |
| light (vertex) | loc | 199.2 | +0.0 % | 0.4 % | 0 % | 0.00 | 0.00 | 32 of 32 | 0 | 0.00 % | 0.00 % |
| light (vertex) | locca2 | 226.5 | +13.7 % | 0.4 % | 0 % | 0.00 | 0.00 | 32 of 32 | 0 | 0.00 % | 0.00 % |
| light (vertex) | vop | 50.2 | -74.8 % | 0.0 % | 0 % | 0.00 | 0.00 | 10 of 32 | 6 | 0.00 % | 0.00 % |
| light (vertex) | vopc | 65.6 | -67.1 % | 1.1 % | 0 % | 0.00 | 0.00 | 10 of 32 | 6 | 0.00 % | 0.00 % |
| light (vertex) | vidiom | 42.4 | -78.7 % | 0.0 % | 0 % | 0.00 | 0.00 | 12 of 32 | 6 | 0.00 % | 0.00 % |
| light (vertex) | native | 124.1 | -37.7 % | 0.0 % | 0 % | 0.00 | 0.00 | 32 of 32 | 0 | 0.05 % | 0.00 % |
| integ (body) | ctx0 | 494.5 | +190.3 % | 0.1 % | 0 % | 0.00 | 0.00 | 128 of 128 | 0 | 0.02 % | 0.00 % |
| integ (body) | ctx | 252.1 | +48.0 % | 0.2 % | 0 % | 0.00 | 0.00 | 128 of 128 | 0 | 0.02 % | 0.00 % |
| integ (body) | loc | 170.3 | +0.0 % | 0.0 % | 0 % | 0.00 | 0.00 | 128 of 128 | 0 | 0.02 % | 0.00 % |
| integ (body) | locca2 | 202.9 | +19.1 % | 0.2 % | 0 % | 0.00 | 0.00 | 128 of 128 | 0 | 0.00 % | 0.00 % |
| integ (body) | vop | 49.1 | -71.2 % | 0.0 % | 0 % | 0.00 | 0.00 | 90 of 128 | 1 | 0.02 % | 0.05 % |
| integ (body) | vopc | 69.3 | -59.3 % | 0.0 % | 0 % | 0.00 | 0.00 | 90 of 128 | 1 | 0.00 % | 0.00 % |
| integ (body) | native | 115.0 | -32.5 % | 0.0 % | 0 % | 0.00 | 0.00 | 128 of 128 | 0 | 0.00 % | 0.00 % |
| dist (distance) | ctx0 | 342.7 | +106.9 % | 0.1 % | 0 % | 0.00 | 0.00 | 16 of 16 | 0 | 0.00 % | 0.00 % |
| dist (distance) | ctx | 181.7 | +9.7 % | 0.0 % | 0 % | 0.00 | 0.00 | 16 of 16 | 0 | 0.02 % | 0.00 % |
| dist (distance) | loc | 165.6 | +0.0 % | 0.2 % | 0 % | 0.00 | 0.00 | 16 of 16 | 0 | 0.02 % | 0.02 % |
| dist (distance) | locca2 | 151.4 | -8.6 % | 0.0 % | 0 % | 0.00 | 0.00 | 16 of 16 | 0 | 0.02 % | 0.00 % |
| dist (distance) | vop | 83.6 | -49.5 % | 0.5 % | 0 % | 0.00 | 0.00 | 5 of 16 | 3 | 0.02 % | 0.00 % |
| dist (distance) | vopc | 99.0 | -40.2 % | 0.0 % | 0 % | 0.00 | 0.00 | 5 of 16 | 3 | 0.02 % | 0.00 % |
| dist (distance) | vidiom | 44.9 | -72.9 % | 0.1 % | 0 % | 0.00 | 0.00 | 7 of 16 | 3 | 0.02 % | 0.00 % |
| dist (distance) | native | 64.0 | -61.4 % | 0.0 % | 0 % | 0.00 | 0.00 | 16 of 16 | 0 | 0.02 % | 0.00 % |

### micro, hot

| kernel | variant | cycles / item | vs loc | spread of clones | stall | I-miss/call | D-miss/call | equal words | max ulp | A-C | runs differ |
|---|---|---|---|---|---|---|---|---|---|---|---|
| micro (call) | mem | 617.2 | +2.8 % | 0.1 % | 0 % | 0.00 | 0.09 | 64 of 64 | 0 | 0.00 % | 0.00 % |
| micro (call) | loc | 600.2 | +0.0 % | 0.1 % | 0 % | 0.00 | 0.09 | 64 of 64 | 0 | 0.01 % | 0.00 % |
| micro (call) | interp | 3882.2 | +546.8 % | 0.0 % | 0 % | 0.00 | 2.19 | 64 of 64 | 0 | 0.03 % | 0.01 % |
| micro (call) | vfpu | 278.9 | -53.5 % | 0.3 % | 0 % | 0.00 | 0.06 | 17 of 64 | 38 | 0.03 % | 0.00 % |
| mempty (call) | mem | 88.2 | +0.0 % | 0.0 % | 1 % | 0.00 | 0.06 | 60 of 60 | 0 | 0.03 % | 0.01 % |
| mempty (call) | loc | 88.2 | +0.0 % | 0.0 % | 1 % | 0.00 | 0.06 | 60 of 60 | 0 | 0.00 % | 0.00 % |
| mempty (call) | interp | 215.0 | +143.8 % | 0.6 % | 15 % | 0.00 | 4.06 | 60 of 60 | 0 | 0.04 % | 0.05 % |
| mempty (call) | vfpu | 71.8 | -18.7 % | 0.0 % | 0 % | 0.00 | 0.00 | 60 of 60 | 0 | 0.01 % | 0.00 % |

### macro, cold

| kernel | variant | cycles / item | vs loc | spread of clones | stall | I-miss/call | D-miss/call | equal words | max ulp | A-C | runs differ |
|---|---|---|---|---|---|---|---|---|---|---|---|
| xform (vector) | ctx0 | 700.3 | +102.1 % | - | 27 % | 33.25 | 15.00 | 64 of 64 | 0 | 0.36 % | 0.28 % |
| xform (vector) | ctx | 420.6 | +21.4 % | - | 34 % | 20.12 | 14.00 | 64 of 64 | 0 | 0.51 % | 0.41 % |
| xform (vector) | loc | 346.5 | +0.0 % | - | 47 % | 23.50 | 16.00 | 64 of 64 | 0 | 0.50 % | 0.10 % |
| xform (vector) | locca2 | 372.3 | +7.4 % | - | 41 % | 20.50 | 16.00 | 64 of 64 | 0 | 0.32 % | 0.16 % |
| xform (vector) | vop | 117.2 | -66.2 % | - | 62 % | 5.25 | 11.00 | 29 of 64 | 32 | 0.38 % | 3.32 % |
| xform (vector) | vopc | 127.0 | -63.3 % | - | 57 % | 5.00 | 12.00 | 29 of 64 | 32 | 0.68 % | 0.74 % |
| xform (vector) | vidiom | 105.2 | -69.6 % | - | 69 % | 5.12 | 11.00 | 31 of 64 | 32 | 0.24 % | 0.57 % |
| xform (vector) | native | 196.0 | -43.4 % | - | 29 % | 2.50 | 10.00 | 64 of 64 | 0 | 1.09 % noisy | 0.26 % |
| mmul (matrix product) | ctx0 | 3890.8 | +138.7 % | - | 48 % | 109.00 | 18.00 | 64 of 64 | 0 | 1.05 % noisy | 0.13 % |
| mmul (matrix product) | ctx | 2495.0 | +53.1 % | - | 52 % | 66.25 | 18.00 | 64 of 64 | 0 | 0.59 % | 1.45 % |
| mmul (matrix product) | loc | 1630.2 | +0.0 % | - | 57 % | 39.00 | 19.00 | 64 of 64 | 0 | 0.78 % | 0.82 % |
| mmul (matrix product) | locca2 | 1661.7 | +1.9 % | - | 57 % | 38.12 | 19.00 | 64 of 64 | 0 | 0.39 % | 0.14 % |
| mmul (matrix product) | vop | 446.8 | -72.6 % | - | 75 % | 5.12 | 14.00 | 8 of 64 | 16 | 0.07 % | 0.06 % |
| mmul (matrix product) | vopc | 517.0 | -68.3 % | - | 70 % | 6.38 | 15.00 | 8 of 64 | 16 | 0.29 % | 0.46 % |
| mmul (matrix product) | vidiom | 351.6 | -78.4 % | - | 86 % | 3.38 | 14.00 | 11 of 64 | 5 | 1.37 % noisy | 0.46 % |
| mmul (matrix product) | native | 847.4 | -48.0 % | - | 34 % | 2.88 | 13.00 | 64 of 64 | 0 | 1.01 % noisy | 0.17 % |
| light (vertex) | ctx0 | 907.0 | +82.5 % | - | 40 % | 32.38 | 14.00 | 32 of 32 | 0 | 1.41 % noisy | 0.50 % |
| light (vertex) | ctx | 561.7 | +13.0 % | - | 49 % | 19.75 | 14.00 | 32 of 32 | 0 | 1.17 % noisy | 0.27 % |
| light (vertex) | loc | 497.0 | +0.0 % | - | 60 % | 21.50 | 15.00 | 32 of 32 | 0 | 0.67 % | 1.52 % |
| light (vertex) | locca2 | 513.0 | +3.2 % | - | 56 % | 19.25 | 15.00 | 32 of 32 | 0 | 1.27 % noisy | 0.97 % |
| light (vertex) | vop | 165.9 | -66.6 % | - | 72 % | 3.62 | 10.00 | 10 of 32 | 6 | 0.18 % | 1.48 % |
| light (vertex) | vopc | 201.7 | -59.4 % | - | 70 % | 4.88 | 11.00 | 10 of 32 | 6 | 1.65 % noisy | 0.00 % |
| light (vertex) | vidiom | 157.5 | -68.3 % | - | 76 % | 3.12 | 10.00 | 12 of 32 | 6 | 1.15 % noisy | 0.64 % |
| light (vertex) | native | 236.4 | -52.4 % | - | 47 % | 2.88 | 9.00 | 32 of 32 | 0 | 0.14 % | 0.93 % |
| integ (body) | ctx0 | 698.3 | +109.2 % | - | 29 % | 25.25 | 26.00 | 128 of 128 | 0 | 0.90 % | 0.67 % |
| integ (body) | ctx | 411.6 | +23.3 % | - | 39 % | 14.12 | 25.00 | 128 of 128 | 0 | 0.13 % | 0.62 % |
| integ (body) | loc | 333.8 | +0.0 % | - | 49 % | 13.00 | 26.00 | 128 of 128 | 0 | 0.08 % | 0.23 % |
| integ (body) | locca2 | 362.3 | +8.5 % | - | 44 % | 12.12 | 25.00 | 128 of 128 | 0 | 0.56 % | 1.15 % |
| integ (body) | vop | 152.4 | -54.3 % | - | 72 % | 3.62 | 22.00 | 90 of 128 | 1 | 0.30 % | 0.93 % |
| integ (body) | vopc | 177.2 | -46.9 % | - | 65 % | 4.50 | 23.00 | 90 of 128 | 1 | 0.40 % | 1.89 % |
| integ (body) | native | 216.9 | -35.0 % | - | 47 % | 2.25 | 21.00 | 128 of 128 | 0 | 0.34 % | 0.19 % |
| dist (distance) | ctx0 | 473.0 | +74.1 % | - | 27 % | 16.38 | 16.00 | 16 of 16 | 0 | 0.65 % | 0.17 % |
| dist (distance) | ctx | 282.6 | +4.0 % | - | 36 % | 10.25 | 15.00 | 16 of 16 | 0 | 0.51 % | 0.41 % |
| dist (distance) | loc | 271.7 | +0.0 % | - | 39 % | 10.38 | 15.00 | 16 of 16 | 0 | 0.48 % | 0.44 % |
| dist (distance) | locca2 | 246.8 | -9.2 % | - | 39 % | 9.38 | 14.00 | 16 of 16 | 0 | 0.86 % | 0.57 % |
| dist (distance) | vop | 147.5 | -45.7 % | - | 43 % | 4.00 | 11.00 | 5 of 16 | 3 | 0.56 % | 0.56 % |
| dist (distance) | vopc | 166.0 | -38.9 % | - | 41 % | 4.12 | 12.00 | 5 of 16 | 3 | 1.52 % noisy | 0.37 % |
| dist (distance) | vidiom | 106.0 | -61.0 % | - | 58 % | 4.25 | 11.00 | 7 of 16 | 3 | 0.84 % | 0.30 % |
| dist (distance) | native | 116.0 | -57.3 % | - | 45 % | 2.00 | 10.00 | 16 of 16 | 0 | 1.34 % noisy | 1.08 % |

### micro, cold

| kernel | variant | cycles / item | vs loc | spread of clones | stall | I-miss/call | D-miss/call | equal words | max ulp | A-C | runs differ |
|---|---|---|---|---|---|---|---|---|---|---|---|
| micro (call) | mem | 1064.4 | +3.3 % | - | 42 % | 36.25 | 18.00 | 64 of 64 | 0 | 0.59 % | 0.89 % |
| micro (call) | loc | 1030.0 | +0.0 % | - | 42 % | 35.25 | 18.00 | 64 of 64 | 0 | 0.47 % | 0.74 % |
| micro (call) | interp | 4405.7 | +327.7 % | - | 12 % | 40.25 | 25.00 | 64 of 64 | 0 | 0.94 % | 0.27 % |
| micro (call) | vfpu | 539.1 | -47.7 % | - | 49 % | 17.25 | 14.00 | 17 of 64 | 38 | 2.26 % noisy | 0.63 % |
| mempty (call) | mem | 290.3 | +4.1 % | - | 70 % | 10.75 | 12.00 | 60 of 60 | 0 | 1.28 % noisy | 0.41 % |
| mempty (call) | loc | 278.9 | +0.0 % | - | 69 % | 9.75 | 12.00 | 60 of 60 | 0 | 0.45 % | 0.07 % |
| mempty (call) | interp | 439.5 | +57.6 % | - | 58 % | 14.75 | 16.00 | 60 of 60 | 0 | 0.68 % | 0.86 % |
| mempty (call) | vfpu | 239.1 | -14.3 % | - | 70 % | 9.75 | 10.00 | 60 of 60 | 0 | 0.92 % | 0.41 % |

### single instructions

The loop around the 32 instructions (5.00 cycles: a turn of 32 nops less 32) is subtracted.

| instruction | form | cycles |
|---|---|---|
| nop | free | 1.00 |
| vadd.q | free | 1.00 |
| vadd.q | chain | 4.84 |
| vmul.q | free | 1.00 |
| vmul.q | chain | 4.84 |
| vscl.q | free | 1.00 |
| vscl.q | chain | 4.84 |
| vdot.q | free | 1.00 |
| vdot.q | chain | 6.84 |
| vtfm4.q | free | 3.91 |
| vtfm4.q | chain | 9.84 |
| vmmul.q | free | 15.84 |
| vmin.q | free | 1.00 |
| vmin.q | chain | 4.84 |
| vdiv.s | free | 13.84 |
| vsqrt.s | free | 1.00 |
| vsqrt.s | chain | 6.84 |
| vrcp.s | free | 1.00 |
| vrcp.s | chain | 6.84 |
| lv.q | free | 1.00 |
| sv.q | free | 6.94 |
| lv.q+sv.q | chain | 9.88 |
| mtv | free | 1.00 |
| mfv | free | 6.00 |
| mtv+mfv | chain | 10.88 |
| add.s | free | 1.00 |
| add.s | chain | 4.88 |
| mul.s | free | 1.00 |
| mul.s | chain | 4.88 |
| div.s | free | 29.84 |
| sqrt.s | free | 28.84 |
| mtc1 | free | 1.00 |
| mfc1 | free | 1.00 |

### accuracy against the VU0 model

| operation | operands | clamp | same bits | same value | 1 ulp | max ulp | same as FPU round-to-nearest | inf / NaN |
|---|---|---|---|---|---|---|---|---|
| add | ordinary | no | 58.1 % | 58.1 % | 41.9 % | 1 | 100.0 % | 0.0 % |
| add | ordinary | yes | 58.1 % | 58.1 % | 41.9 % | 1 | 100.0 % | 0.0 % |
| add | any exponent | no | 51.8 % | 51.8 % | 48.2 % | 1 | 100.0 % | 0.0 % |
| add | any exponent | yes | 51.8 % | 51.8 % | 48.2 % | 1 | 100.0 % | 0.0 % |
| add | one denormal | no | 100.0 % | 100.0 % | 0.0 % | 0 | 100.0 % | 0.0 % |
| add | one denormal | yes | 100.0 % | 100.0 % | 0.0 % | 0 | 100.0 % | 0.0 % |
| add | one exponent 255 | no | 0.0 % | 0.0 % | 0.0 % | 0 | 0.0 % | 100.0 % |
| add | one exponent 255 | yes | 48.5 % | 48.5 % | 51.5 % | 1 | 100.0 % | 0.0 % |
| mul | ordinary | no | 48.2 % | 48.2 % | 51.8 % | 1 | 100.0 % | 0.0 % |
| mul | ordinary | yes | 48.2 % | 48.2 % | 51.8 % | 1 | 100.0 % | 0.0 % |
| mul | any exponent | no | 49.1 % | 49.1 % | 38.0 % | 1 | 87.1 % | 12.9 % |
| mul | any exponent | yes | 62.0 % | 62.0 % | 38.0 % | 1 | 100.0 % | 0.0 % |
| mul | one denormal | no | 100.0 % | 100.0 % | 0.0 % | 0 | 100.0 % | 0.0 % |
| mul | one denormal | yes | 100.0 % | 100.0 % | 0.0 % | 0 | 100.0 % | 0.0 % |
| mul | one exponent 255 | no | 0.0 % | 0.0 % | 0.0 % | 0 | 0.0 % | 100.0 % |
| mul | one exponent 255 | yes | 100.0 % | 100.0 % | 0.0 % | 0 | 100.0 % | 0.0 % |
| madd | ordinary | no | 39.6 % | 39.6 % | 46.8 % | 128 | 100.0 % | 0.0 % |
| madd | ordinary | yes | 39.6 % | 39.6 % | 46.8 % | 128 | 100.0 % | 0.0 % |
| madd | any exponent | no | 39.5 % | 39.5 % | 36.5 % | 8 | 87.3 % | 12.7 % |
| madd | any exponent | yes | 45.9 % | 45.9 % | 42.2 % | 1104757 | 100.0 % | 0.0 % |
| madd | one denormal | no | 100.0 % | 100.0 % | 0.0 % | 0 | 100.0 % | 0.0 % |
| madd | one denormal | yes | 100.0 % | 100.0 % | 0.0 % | 0 | 100.0 % | 0.0 % |
| madd | one exponent 255 | no | 0.0 % | 0.0 % | 0.0 % | 0 | 0.0 % | 100.0 % |
| madd | one exponent 255 | yes | 49.8 % | 49.8 % | 50.2 % | 1 | 100.0 % | 0.0 % |
| dot3 | ordinary | no | 19.3 % | 19.3 % | 57.8 % | 128 | 61.5 % | 0.0 % |
| dot3 | ordinary | yes | 19.3 % | 19.3 % | 57.8 % | 128 | 61.5 % | 0.0 % |
| dot3 | any exponent | no | 21.7 % | 21.7 % | 33.8 % | 33 | 45.5 % | 32.6 % |
| dot3 | any exponent | yes | 34.6 % | 34.6 % | 46.5 % | 4076863487 | 76.9 % | 0.0 % |
| dot3 | one denormal | no | 36.3 % | 36.3 % | 58.0 % | 4 | 66.7 % | 0.0 % |
| dot3 | one denormal | yes | 36.3 % | 36.3 % | 58.0 % | 4 | 66.7 % | 0.0 % |
| dot3 | one exponent 255 | no | 0.0 % | 0.0 % | 0.0 % | 0 | 0.0 % | 100.0 % |
| dot3 | one exponent 255 | yes | 24.5 % | 24.5 % | 51.4 % | 2 | 100.0 % | 0.0 % |
| matvec row | ordinary | no | 13.0 % | 13.0 % | 45.9 % | 64 | 54.6 % | 0.0 % |
| matvec row | ordinary | yes | 13.0 % | 13.0 % | 45.9 % | 64 | 54.6 % | 0.0 % |
| matvec row | any exponent | no | 14.4 % | 14.5 % | 25.3 % | 2134062062 | 37.3 % | 42.2 % |
| matvec row | any exponent | yes | 28.3 % | 28.4 % | 39.5 % | 4221252607 | 78.2 % | 0.0 % |
| matvec row | one denormal | no | 19.1 % | 19.1 % | 57.9 % | 32 | 58.0 % | 0.0 % |
| matvec row | one denormal | yes | 19.1 % | 19.1 % | 57.9 % | 32 | 58.0 % | 0.0 % |
| matvec row | one exponent 255 | no | 0.0 % | 0.0 % | 0.0 % | 0 | 0.0 % | 100.0 % |
| matvec row | one exponent 255 | yes | 13.4 % | 13.4 % | 36.5 % | 3 | 100.0 % | 0.0 % |
| div | ordinary | no | 48.3 % | 48.3 % | 51.7 % | 1 | 100.0 % | 0.0 % |
| div | ordinary | yes | 48.3 % | 48.3 % | 51.7 % | 1 | 100.0 % | 0.0 % |
| div | any exponent | no | 47.9 % | 47.9 % | 39.9 % | 1 | 87.9 % | 12.1 % |
| div | any exponent | yes | 60.1 % | 60.1 % | 39.9 % | 1 | 100.0 % | 0.0 % |
| div | one denormal | no | 50.0 % | 50.0 % | 0.0 % | 0 | 50.0 % | 50.0 % |
| div | one denormal | yes | 100.0 % | 100.0 % | 0.0 % | 0 | 100.0 % | 0.0 % |
| div | one exponent 255 | no | 15.8 % | 15.8 % | 0.0 % | 66597433 | 15.8 % | 75.0 % |
| div | one exponent 255 | yes | 68.4 % | 68.4 % | 31.6 % | 1 | 100.0 % | 0.0 % |
| sqrt | ordinary | no | 13.7 % | 13.7 % | 27.1 % | 5 | 7.2 % | 0.0 % |
| sqrt | ordinary | yes | 13.7 % | 13.7 % | 27.1 % | 5 | 7.2 % | 0.0 % |
| sqrt | any exponent | no | 15.5 % | 15.5 % | 27.0 % | 6 | 8.1 % | 0.0 % |
| sqrt | any exponent | yes | 15.5 % | 15.5 % | 27.0 % | 6 | 8.1 % | 0.0 % |
| sqrt | one denormal | no | 100.0 % | 100.0 % | 0.0 % | 0 | 100.0 % | 0.0 % |
| sqrt | one denormal | yes | 100.0 % | 100.0 % | 0.0 % | 0 | 100.0 % | 0.0 % |
| sqrt | one exponent 255 | no | 0.0 % | 0.0 % | 0.0 % | 0 | 0.0 % | 100.0 % |
| sqrt | one exponent 255 | yes | 0.0 % | 0.0 % | 0.0 % | 3 | 0.0 % | 0.0 % |

### VU1: 64 vertices

| variant | mode | cycles / vertex | stall | I-miss | D-miss per vertex |
|---|---|---|---|---|---|
| scalar | hot | 218.5 | 2.81 | 0.00 | 0.00 |
| scalar | cold | 256.4 | 43.72 | 0.11 | 0.45 |
| vfpu | hot | 57.6 | 2.83 | 0.00 | 0.00 |
| vfpu | cold | 89.6 | 37.59 | 0.09 | 0.45 |
| copy | hot | 20.4 | 2.81 | 0.00 | 0.00 |
| copy | cold | 58.2 | 40.31 | 0.06 | 0.48 |
