# GMEMBENCH. Build: bash ../tools/build.sh gmembench (WSL, pspdev)
.DEFAULT_GOAL := all
BUILD_NUM_SRC := $(shell sed -n 's/^\#define BUILD_NUM \([0-9]*\).*/\1/p' main.c)
TARGET = GMEMBENCH
OBJS = main.o cases.o kern.o ../common/psb_core.o ../common/psb_hw.o ../common/psb_ku.o
INCDIR = . ../common ../transbench/rt/y
CFLAGS = -O2 -G0 -std=gnu11 -Wall -Wextra -fno-fast-math -fno-math-errno -frounding-math -ffp-contract=off -fsched-pressure $(EXTRA_CFLAGS)
LIBS = -lpspdmac -lpspdebug -lpspdisplay -lpsppower -lpspctrl
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = GMEMBENCH b$(BUILD_NUM_SRC) - guest memory
PSP_EBOOT_ICON = ICON0.PNG
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
kern.o: spr.inc kern.h gmem.h
cases.o: kern.h gmem.h
main.o: gmem.h
