# TRANSBENCH. Build in WSL: ./build.sh (needs pspdev; the generated files come from tools/gen_transbench.py)
BUILD_NUM_SRC := $(shell sed -n 's/^\#define BUILD_NUM \([0-9]*\).*/\1/p' main.c)
.DEFAULT_GOAL := all
TARGET = TRANSBENCH
include gen/cells.mk
OBJS = main.o rt_stub.o ../common/psb_core.o ../common/psb_hw.o ../common/psb_ku.o $(CELL_OBJS)
INCDIR = . ../common
CFLAGS = -O2 -G0 -std=gnu11 -Wall -Wextra -fno-fast-math -fno-math-errno -frounding-math -ffp-contract=off $(EXTRA_CFLAGS)
# PS2RC's flags for translated code; no identical-code folding: the clones must stay separate
CELL_CFLAGS = -O2 -G0 -std=gnu11 -w -I. -I../common -fno-fast-math -fno-math-errno -frounding-math \
              -ffp-contract=off -fsched-pressure -fno-ipa-icf
LIBS = -lpspdebug -lpspdisplay -lpsppower -lpspctrl
EXTRA_TARGETS = EBOOT.PBP
EXTRA_CLEAN = $(CELL_OBJS)
PSP_EBOOT_TITLE = TRANSBENCH b$(BUILD_NUM_SRC) - guest code cost
PSP_EBOOT_ICON = ICON0.PNG
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
main.o rt_stub.o: CFLAGS += -Irt/y
main.o rt_stub.o: gen/expect.h gen/cells.h
