# VUBENCH. Build: bash ../tools/build.sh vubench (WSL, pspdev; the generated files come from tools/gen_vubench.py)
.DEFAULT_GOAL := all
BUILD_NUM_SRC := $(shell sed -n 's/^\#define BUILD_NUM \([0-9]*\).*/\1/p' main.c)
TARGET = VUBENCH
include gen/cells.mk
OBJS = main.o micro_rt.o ops.o accuracy.o vu1.o gen/micro_mem.o gen/micro_loc.o ../transbench/rt_stub.o \
       ../common/psb_core.o ../common/psb_hw.o ../common/psb_ku.o $(CELL_OBJS)
INCDIR = . ../common ../transbench ../transbench/rt/y
CFLAGS = -O2 -G0 -std=gnu11 -Wall -Wextra -fno-fast-math -fno-math-errno -frounding-math -ffp-contract=off $(EXTRA_CFLAGS)
CELL_CFLAGS = -O2 -G0 -std=gnu11 -w -I. -I../common -I../transbench -fno-fast-math -fno-math-errno -frounding-math \
              -ffp-contract=off -fsched-pressure -fno-ipa-icf
LIBS = -lpspdebug -lpspdisplay -lpsppower -lpspctrl
EXTRA_TARGETS = EBOOT.PBP
EXTRA_CLEAN = $(CELL_OBJS)
PSP_EBOOT_TITLE = VUBENCH b$(BUILD_NUM_SRC) - VU0 and VU1 code
PSP_EBOOT_ICON = ICON0.PNG
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
main.o: gen/expect.h gen/cells.h
$(CELL_OBJS): vfpu.inc native.inc clones.h
