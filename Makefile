# GameCube flying prototype. Needs devkitPPC and libogc:
#   devkitPro pacman:  sudo dkp-pacman -S gamecube-dev
# and the environment variables the installer sets (DEVKITPRO, DEVKITPPC).
#
#   make        build ball-itch.dol
#   make clean
#
# Host-side tests do not need devkitPPC:  make -C test

ifeq ($(strip $(DEVKITPPC)),)
$(error DEVKITPPC is not set. Install devkitPPC and libogc, then set DEVKITPRO and DEVKITPPC)
endif

include $(DEVKITPPC)/gamecube_rules

.DEFAULT_GOAL := all

CC := $(DEVKITPPC)/bin/powerpc-eabi-gcc

TARGET := ball-itch
SOURCES := src/main.c src/render.c src/camera.c src/sim/sim.c
OBJECTS := $(SOURCES:.c=.o)

CFLAGS := -g -O2 -Wall -Wextra $(MACHDEP) -I$(LIBOGC_INC) -Isrc
LDFLAGS := -g $(MACHDEP) -Wl,-Map,$(TARGET).map
LIBS := -L$(LIBOGC_LIB) -logc -lm

all: $(TARGET).dol

$(TARGET).elf: $(OBJECTS)
	$(CC) $(LDFLAGS) $(OBJECTS) $(LIBS) -o $@

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJECTS) $(TARGET).elf $(TARGET).dol $(TARGET).map

.PHONY: all clean
