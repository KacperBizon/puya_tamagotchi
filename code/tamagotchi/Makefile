CC = arm-none-eabi-gcc
OBJCOPY = arm-none-eabi-objcopy
SIZE = arm-none-eabi-size
CFLAGS = -mcpu=cortex-m0plus -mthumb -Os -Wall -Wextra -ffreestanding -ffunction-sections -fdata-sections -fno-tree-loop-distribute-patterns
CPPFLAGS += -I. -Idrivers
LDFLAGS = -T linker.ld -nostdlib -Wl,--gc-sections

SOURCES = main.c startup.c gfx.c art.c feedback.c games/random.c games/pet.c games/snake.c games/tetris.c \
          drivers/board.c drivers/buzzer.c drivers/i2c.c drivers/oled.c drivers/timebase.c
OBJS = $(SOURCES:.c=.o)

all: firmware.bin

sprites:
	python3 assets/pack_butterfly.py assets/butterfly.png assets/butterfly.h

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
	$(RM) $(OBJS) $(OBJS:.o=.d) firmware.elf firmware.bin

-include $(OBJS:.o=.d)
.PHONY: all clean flash sprites
