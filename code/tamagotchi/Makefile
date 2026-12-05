CC = arm-none-eabi-gcc
OBJCOPY = arm-none-eabi-objcopy
SIZE = arm-none-eabi-size
CFLAGS = -mcpu=cortex-m0plus -mthumb -Os -Wall -Wextra -ffreestanding -ffunction-sections -fdata-sections -fno-tree-loop-distribute-patterns
CPPFLAGS += -I. -Idrivers
LDFLAGS = -T linker.ld -nostdlib -Wl,--gc-sections

SOURCES = main.c startup.c gfx.c art.c feedback.c games/random.c games/pet.c games/snake.c games/tetris.c \
          drivers/board.c drivers/buzzer.c drivers/i2c.c drivers/oled.c drivers/timebase.c
OBJS = $(SOURCES:.c=.o)
HOSTCC ?= cc
HOSTCFLAGS ?= -std=c11 -O2 -Wall -Wextra -Werror
HOST_SOURCES = $(filter-out startup.c drivers/board.c drivers/buzzer.c drivers/i2c.c drivers/timebase.c,$(SOURCES))
HEADERS = $(wildcard *.h drivers/*.h games/*.h assets/*.h)

all: firmware.bin

sprites:
	python3 assets/pack_butterfly.py assets/butterfly.png assets/butterfly.h

tests/host_board: tests/host_board.c $(HOST_SOURCES) $(HEADERS)
	$(HOSTCC) $(CPPFLAGS) $(HOSTCFLAGS) -DGFX_CHECK_BOUNDS $< $(HOST_SOURCES) -o $@

tests/game_limits: tests/game_limits.c games/snake.c games/tetris.c games/random.c gfx.c art.c $(HEADERS)
	$(HOSTCC) $(CPPFLAGS) $(HOSTCFLAGS) -DGFX_CHECK_BOUNDS $< games/random.c gfx.c art.c -o $@

tests/peripherals: tests/peripherals.c drivers/board.c drivers/buzzer.c drivers/i2c.c $(HEADERS)
	$(HOSTCC) $(CPPFLAGS) $(HOSTCFLAGS) $< -o $@

check: firmware.bin tests/host_board tests/game_limits tests/peripherals
	./tests/peripherals
	./tests/game_limits
	python3 tests/screens.py ./tests/host_board

preview: tests/host_board
	python3 tests/screens.py ./tests/host_board --preview preview.png

%.o: %.c
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

firmware.elf: $(OBJS) linker.ld
	$(CC) $(CFLAGS) $(OBJS) $(LDFLAGS) -o $@ -lgcc
	$(SIZE) $@

firmware.bin: firmware.elf
	$(OBJCOPY) -O binary $< $@

flash: firmware.elf
	pyocd flash -t py32f002bx5 $<

clean:
	$(RM) $(OBJS) $(OBJS:.o=.d) firmware.elf firmware.bin tests/host_board tests/game_limits tests/peripherals preview.png

-include $(OBJS:.o=.d)
.PHONY: all clean flash sprites check preview
