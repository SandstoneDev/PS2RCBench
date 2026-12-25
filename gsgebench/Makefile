# GSGEBENCH. Build: bash ../tools/build.sh gsgebench (WSL, pspdev)
.DEFAULT_GOAL := all
BUILD_NUM_SRC := $(shell sed -n 's/^\#define BUILD_NUM \([0-9]*\).*/\1/p' main.c)
TARGET = GSGEBENCH
OBJS = main.o cases.o conv.o geom.o ge.o ../common/psb_core.o ../common/psb_hw.o ../common/psb_ku.o
INCDIR = . ../common
CFLAGS = -O2 -G0 -std=gnu11 -Wall -Wextra -fno-fast-math -fno-math-errno -frounding-math -ffp-contract=off -fsched-pressure $(EXTRA_CFLAGS)
LIBS = -lpspgu -lpspge -lpspdmac -lpspdebug -lpspdisplay -lpsppower -lpspctrl
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = GSGEBENCH b$(BUILD_NUM_SRC) - PS2 graphics to the GE
PSP_EBOOT_ICON = ICON0.PNG
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
main.o cases.o conv.o geom.o ge.o: gsge.h ge.h
