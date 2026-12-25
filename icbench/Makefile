# ICBENCH. Build: bash ../tools/build.sh icbench (WSL, pspdev). Part 2 links objects of ../transbench.
.DEFAULT_GOAL := all
BUILD_NUM_SRC := $(shell sed -n 's/^\#define BUILD_NUM \([0-9]*\).*/\1/p' main.c)
TARGET = ICBENCH
KERNELS = list upd copy mmi mtx fpb call ind sw i64
TB = $(addprefix obj/,$(KERNELS:%=L4_%.o) $(KERNELS:%=Os_%.o) L3_copy.o L2_mmi.o L5_ind.o tramp_call.o)
OBJS = main.o gen.o ../transbench/rt_stub.o ../common/psb_core.o ../common/psb_hw.o ../common/psb_ku.o $(addprefix ../transbench/,$(TB))
INCDIR = . ../common ../transbench ../transbench/rt/y
CFLAGS = -O2 -G0 -std=gnu11 -Wall -Wextra -fno-fast-math -fno-math-errno -frounding-math -ffp-contract=off $(EXTRA_CFLAGS)
LIBS = -lpspdebug -lpspdisplay -lpsppower -lpspctrl
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = ICBENCH b$(BUILD_NUM_SRC) - code size and placement
PSP_EBOOT_ICON = ICON0.PNG
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
