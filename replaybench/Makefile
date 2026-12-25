# REPLAYBENCH. Build: bash ../tools/build.sh replaybench (WSL, pspdev). Needs replay.bin next to the EBOOT, see README.md
.DEFAULT_GOAL := all
BUILD_NUM_SRC := $(shell sed -n 's/^\#define BUILD_NUM \([0-9]*\).*/\1/p' main.c)
TARGET = REPLAYBENCH
OBJS = main.o ../icbench/gen.o ../common/psb_core.o ../common/psb_hw.o ../common/psb_ku.o
INCDIR = . ../common
CFLAGS = -O2 -G0 -std=gnu11 -Wall -Wextra $(EXTRA_CFLAGS)
LIBS = -lpspdebug -lpspdisplay -lpsppower -lpspctrl
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = REPLAYBENCH b$(BUILD_NUM_SRC) - link order on a real frame
PSP_EBOOT_ICON = ICON0.PNG
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
