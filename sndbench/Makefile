# SNDBENCH. Build: bash ../tools/build.sh sndbench (WSL, pspdev)
.DEFAULT_GOAL := all
BUILD_NUM_SRC := $(shell sed -n 's/^\#define BUILD_NUM \([0-9]*\).*/\1/p' main.c)
TARGET = SNDBENCH
OBJS = main.o cases.o mix.o spu2_lite.o me_work.o ../common/psb_me.o ../common/psb_core.o ../common/psb_hw.o ../common/psb_ku.o
INCDIR = . ../common
CFLAGS = -O2 -G0 -std=gnu11 -Wall -Wextra -fno-fast-math -fno-math-errno -frounding-math -ffp-contract=off -fsched-pressure $(EXTRA_CFLAGS)
LIBS = -lpspdebug -lpspdisplay -lpsppower -lpspctrl
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = SNDBENCH b$(BUILD_NUM_SRC) - SPU2 sound
PSP_EBOOT_ICON = ICON0.PNG
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
main.o cases.o mix.o me_work.o: snd.h spu2_lite.h
# also run on the Media Engine: nothing GCC could turn into a libc call, no jump tables
spu2_lite.o me_work.o ../common/psb_me.o: CFLAGS += -fno-jump-tables -fno-tree-loop-distribute-patterns -fno-stack-protector
