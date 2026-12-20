CC = arm-none-eabi-gcc
OBJCOPY = arm-none-eabi-objcopy
SIZE = arm-none-eabi-size
CFLAGS = -mcpu=cortex-m0plus -mthumb -Os -Wall -Wextra -ffreestanding -ffunction-sections -fdata-sections -fno-tree-loop-distribute-patterns $(SIZEFLAGS)
# Link-time optimization plus the passes that were found to grow this firmware, switched off.
SIZEFLAGS = -flto -flto-partition=none -fno-inline-functions-called-once -fno-move-loop-invariants -fno-thread-jumps -fno-tree-fre
CPPFLAGS += -I. -Idrivers
LDFLAGS = -T linker.ld -nostdlib -Wl,--gc-sections

SOURCES = save.c main.c startup.c gfx.c art.c feedback.c games/random.c games/shadow.c games/snake.c games/tetris.c games/gallery.c \
          drivers/board.c drivers/buzzer.c drivers/i2c.c drivers/oled.c drivers/timebase.c
OBJS = $(SOURCES:.c=.o)
HOSTCC ?= cc
PYTHON ?= python3
HOSTCFLAGS ?= -std=c11 -O2 -Wall -Wextra -Werror
HOST_SOURCES = $(filter-out startup.c drivers/board.c drivers/buzzer.c drivers/i2c.c drivers/timebase.c,$(SOURCES))
HEADERS = $(wildcard *.h drivers/*.h games/*.h assets/*.h)

all: firmware.bin

sprites:
	$(PYTHON) assets/pack_butterfly.py assets/butterfly.png assets/butterfly.h assets/gallery/butterfly.gif

# Options: make gallery GALLERY_FLAGS="--max-frames 4 --threshold 128"
gallery:
	$(PYTHON) assets/pack_gallery.py assets/gallery assets/gallery.h $(GALLERY_FLAGS)

tests/host_board: tests/host_board.c $(HOST_SOURCES) $(HEADERS)
	$(HOSTCC) $(CPPFLAGS) $(HOSTCFLAGS) -DGFX_CHECK_BOUNDS $< $(HOST_SOURCES) -o $@

tests/game_limits: tests/game_limits.c games/snake.c games/tetris.c games/random.c gfx.c art.c $(HEADERS)
	$(HOSTCC) $(CPPFLAGS) $(HOSTCFLAGS) -DGFX_CHECK_BOUNDS $< save.c games/random.c gfx.c art.c -o $@

tests/peripherals: tests/peripherals.c drivers/board.c drivers/buzzer.c drivers/i2c.c $(HEADERS)
	$(HOSTCC) $(CPPFLAGS) $(HOSTCFLAGS) $< -o $@

tests/save_recovery: tests/save_recovery.c save.c save.h
	$(HOSTCC) $(CPPFLAGS) $(HOSTCFLAGS) $< -o $@

tests/shadow: tests/shadow.c games/shadow.c save.c gfx.c $(HEADERS)
	$(HOSTCC) $(CPPFLAGS) $(HOSTCFLAGS) $< save.c gfx.c -o $@

check: tests/shadow tests/save_recovery firmware.bin tests/host_board tests/game_limits tests/peripherals
	./tests/shadow
	./tests/save_recovery
	./tests/peripherals
	./tests/game_limits
	$(PYTHON) tests/screens.py ./tests/host_board

preview: tests/host_board
	$(PYTHON) tests/screens.py ./tests/host_board --preview preview.png

# The vector table mixes weak and strong handlers, so keep it out of link-time optimization.
startup.o: CFLAGS += -fno-lto

%.o: %.c
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

firmware.elf: $(OBJS) linker.ld
	$(CC) $(CFLAGS) $(OBJS) $(LDFLAGS) -o $@ -lgcc
	$(SIZE) $@

firmware.bin: firmware.elf
	$(OBJCOPY) -O binary $< $@

flash: firmware.elf
	pyocd flash --erase sector -t py32f002bx5 $<

clean:
	$(RM) $(OBJS) $(OBJS:.o=.d) firmware.elf firmware.bin tests/host_board tests/game_limits tests/peripherals tests/save_recovery tests/shadow preview.png

-include $(OBJS:.o=.d)
.PHONY: all clean flash sprites gallery check preview
