ARM_CC ?= $(shell command -v arm-none-eabi-gcc || \
                  find /Applications/STM32CubeIDE.app -name arm-none-eabi-gcc -print -quit 2>/dev/null)
ARM_OBJCOPY ?= $(dir $(ARM_CC))arm-none-eabi-objcopy
CUBE_H7 ?= $(HOME)/STM32Cube/Repository/STM32Cube_FW_H7_V1.13.1

CMSIS = $(CUBE_H7)/Drivers/CMSIS
DEVICE = $(CMSIS)/Device/ST/STM32H7xx
BOARD = $(CUBE_H7)/Projects/NUCLEO-H723ZG
STARTUP = $(DEVICE)/Source/Templates/gcc/startup_stm32h723xx.s
SYSTEM = $(DEVICE)/Source/Templates/system_stm32h7xx.c
FLASH_LINKER = $(BOARD)/Examples_LL/CORTEX/CORTEX_MPU/STM32CubeIDE/STM32H723ZGTX_FLASH.ld
ARM_FLAGS = -mcpu=cortex-m7 -mthumb -mfloat-abi=soft -DSTM32H723xx \
            -I"$(CMSIS)/Include" -I"$(DEVICE)/Include" \
            -std=c11 -O2 -g -Wall -Wextra -ffunction-sections -fdata-sections
SOURCES = demo/bringup.c $(STARTUP) $(SYSTEM)

.PHONY: firmware ram-demo
firmware: build/bringup.bin
ram-demo: build/bringup-ram.bin

build/bringup.elf: $(SOURCES) $(FLASH_LINKER) Makefile
	mkdir -p build
	"$(ARM_CC)" $(ARM_FLAGS) $(SOURCES) -T"$(FLASH_LINKER)" \
	    --specs=nosys.specs -Wl,--gc-sections -o $@

build/bringup-ram.ld: $(FLASH_LINKER) Makefile
	mkdir -p build
	sed 's/0x08000000,   LENGTH = 1024K/0x24000000,   LENGTH = 128K/' "$<" > $@
	grep -q 'ORIGIN = 0x24000000' $@

build/bringup-ram.elf: $(SOURCES) build/bringup-ram.ld Makefile
	"$(ARM_CC)" $(ARM_FLAGS) $(SOURCES) -Tbuild/bringup-ram.ld \
	    --specs=nosys.specs -Wl,--gc-sections -o $@

build/%.bin: build/%.elf
	"$(ARM_OBJCOPY)" -O binary $< $@
