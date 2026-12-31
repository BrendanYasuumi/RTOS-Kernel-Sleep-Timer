CC ?= cc
WORKLOAD_TASKS ?= 4
TIME_SLICING ?= 0
SLICE_SUFFIX = $(if $(filter 1,$(TIME_SLICING)),-slice)
SLICE_FLAGS = -DRTOS_TIME_SLICING=$(TIME_SLICING)
WORKLOAD_SUFFIX = $(if $(filter 4,$(WORKLOAD_TASKS)),,-$(WORKLOAD_TASKS))$(SLICE_SUFFIX)
WORKLOAD_FLAGS = $(SLICE_FLAGS) -falign-loops=16 -DWORKLOAD_TASKS=$(WORKLOAD_TASKS) -DRTOS_MAX_TASKS=$(WORKLOAD_TASKS)
ARM_CC ?= $(shell command -v arm-none-eabi-gcc || \
                  find /Applications/STM32CubeIDE.app -name arm-none-eabi-gcc -print -quit 2>/dev/null)
ARM_OBJCOPY ?= $(dir $(ARM_CC))arm-none-eabi-objcopy
CUBE_H7 ?= $(HOME)/STM32Cube/Repository/STM32Cube_FW_H7_V1.13.1

CMSIS = $(CUBE_H7)/Drivers/CMSIS
DEVICE = $(CMSIS)/Device/ST/STM32H7xx
BOARD = $(CUBE_H7)/Projects/NUCLEO-H723ZG
FREERTOS = $(CUBE_H7)/Middlewares/Third_Party/FreeRTOS/Source
STARTUP = $(DEVICE)/Source/Templates/gcc/startup_stm32h723xx.s
SYSTEM = $(DEVICE)/Source/Templates/system_stm32h7xx.c
FLASH_LINKER = $(BOARD)/Examples_LL/CORTEX/CORTEX_MPU/STM32CubeIDE/STM32H723ZGTX_FLASH.ld
ARM_FLAGS = -mcpu=cortex-m7 -mthumb -mfloat-abi=soft -DSTM32H723xx \
            -I"$(CMSIS)/Include" -I"$(DEVICE)/Include" \
            -std=c11 -O2 -g -Wall -Wextra -ffunction-sections -fdata-sections
FREERTOS_PORT = $(FREERTOS)/portable/GCC/ARM_CM7/r0p1
FREERTOS_INCLUDES = -Ibenchmark -I"$(FREERTOS)/include" -I"$(FREERTOS_PORT)"
STARTUP_SOURCES = $(STARTUP) $(SYSTEM)
SOURCES = demo/bringup.c $(STARTUP_SOURCES)
SCHEDULER_SOURCES = src/scheduler.c src/sleep_queue.c
KERNEL_SOURCES = src/kernel.c $(SCHEDULER_SOURCES) src/context.S
KERNEL_HEADERS = include/rtos.h src/scheduler.h
COOP_SOURCES = demo/cooperative.c tests/context_registers.S

.PHONY: firmware ram-demo cooperative preemptive sleep benchmark workload slice-test test
firmware: build/bringup.bin
ram-demo: build/bringup-ram.bin
cooperative: build/cooperative-ram.bin
preemptive: build/preemptive-ram.bin
sleep: build/sleep-ram.bin
benchmark: build/benchmark-ram.bin
workload: build/workload-wheel$(WORKLOAD_SUFFIX)-ram.bin build/workload-sorted$(WORKLOAD_SUFFIX)-ram.bin build/workload-freertos$(WORKLOAD_SUFFIX)-ram.bin
slice-test: build/slice-wheel$(SLICE_SUFFIX)-ram.bin build/slice-freertos$(SLICE_SUFFIX)-ram.bin
test: build/scheduler-test build/sorted-test build/scheduler-test-wide build/sorted-test-wide
	./build/scheduler-test
	./build/sorted-test
	./build/scheduler-test-wide
	./build/sorted-test-wide

build/scheduler-test: tests/scheduler_test.c $(SCHEDULER_SOURCES) $(KERNEL_HEADERS)
	mkdir -p build
	$(CC) -std=c11 -Wall -Wextra -Werror -Iinclude -Isrc tests/scheduler_test.c $(SCHEDULER_SOURCES) -o $@

build/sorted-test: tests/scheduler_test.c src/scheduler.c benchmark/sorted_sleep.c $(KERNEL_HEADERS)
	mkdir -p build
	$(CC) -std=c11 -Wall -Wextra -Werror -DRTOS_BENCH_SORTED -Iinclude -Isrc $(filter %.c,$^) -o $@

build/scheduler-test-wide: tests/scheduler_test.c $(SCHEDULER_SOURCES) $(KERNEL_HEADERS)
	mkdir -p build
	$(CC) -std=c11 -Wall -Wextra -Werror -DRTOS_MAX_TASKS=63 -Iinclude -Isrc $(filter %.c,$^) -o $@

build/sorted-test-wide: tests/scheduler_test.c src/scheduler.c benchmark/sorted_sleep.c $(KERNEL_HEADERS)
	mkdir -p build
	$(CC) -std=c11 -Wall -Wextra -Werror -DRTOS_MAX_TASKS=63 -DRTOS_BENCH_SORTED -Iinclude -Isrc $(filter %.c,$^) -o $@

build/bringup.elf: $(SOURCES) $(FLASH_LINKER) Makefile
	mkdir -p build
	"$(ARM_CC)" $(ARM_FLAGS) $(SOURCES) -T"$(FLASH_LINKER)" \
	    --specs=nosys.specs -Wl,--gc-sections -o $@

build/ram.ld: $(FLASH_LINKER) Makefile
	mkdir -p build
	sed 's/0x08000000,   LENGTH = 1024K/0x24000000,   LENGTH = 128K/' "$<" > $@
	grep -q 'ORIGIN = 0x24000000' $@

build/bringup-ram.elf: $(SOURCES) build/ram.ld Makefile
	"$(ARM_CC)" $(ARM_FLAGS) $(SOURCES) -Tbuild/ram.ld \
	    --specs=nosys.specs -Wl,--gc-sections -o $@

build/cooperative-ram.elf: $(COOP_SOURCES) $(KERNEL_SOURCES) $(KERNEL_HEADERS) $(STARTUP_SOURCES) build/ram.ld Makefile
	"$(ARM_CC)" $(ARM_FLAGS) -Iinclude $(COOP_SOURCES) $(KERNEL_SOURCES) $(STARTUP_SOURCES) \
	    -Tbuild/ram.ld --specs=nosys.specs -Wl,--gc-sections -o $@

build/preemptive-ram.elf build/sleep-ram.elf: build/%-ram.elf: demo/%.c $(KERNEL_SOURCES) $(KERNEL_HEADERS) $(STARTUP_SOURCES) build/ram.ld Makefile
	"$(ARM_CC)" $(ARM_FLAGS) -Iinclude $< $(KERNEL_SOURCES) $(STARTUP_SOURCES) \
	    -Tbuild/ram.ld --specs=nosys.specs -Wl,--gc-sections -o $@

build/benchmark-ram.elf: benchmark/queue.c benchmark/FreeRTOSConfig.h src/sleep_queue.c $(KERNEL_HEADERS) \
                         $(FREERTOS)/list.c $(STARTUP_SOURCES) build/ram.ld Makefile
	"$(ARM_CC)" $(ARM_FLAGS) -Iinclude -Isrc $(FREERTOS_INCLUDES) \
	    benchmark/queue.c src/sleep_queue.c "$(FREERTOS)/list.c" $(STARTUP_SOURCES) \
	    -Tbuild/ram.ld --specs=nosys.specs -Wl,--gc-sections -o $@

build/workload-wheel$(WORKLOAD_SUFFIX)-ram.elf: benchmark/workload.c $(KERNEL_SOURCES) $(KERNEL_HEADERS) $(STARTUP_SOURCES) build/ram.ld Makefile
	"$(ARM_CC)" $(ARM_FLAGS) $(WORKLOAD_FLAGS) -Iinclude $< $(KERNEL_SOURCES) $(STARTUP_SOURCES) \
	    -Tbuild/ram.ld --specs=nosys.specs -Wl,--gc-sections -o $@

SORTED_KERNEL_SOURCES = $(filter-out src/sleep_queue.c,$(KERNEL_SOURCES)) benchmark/sorted_sleep.c
build/workload-sorted$(WORKLOAD_SUFFIX)-ram.elf: benchmark/workload.c $(SORTED_KERNEL_SOURCES) $(KERNEL_HEADERS) $(STARTUP_SOURCES) build/ram.ld Makefile
	"$(ARM_CC)" $(ARM_FLAGS) $(WORKLOAD_FLAGS) -DRTOS_BENCH_SORTED -Iinclude -Isrc $< $(SORTED_KERNEL_SOURCES) $(STARTUP_SOURCES) \
	    -Tbuild/ram.ld --specs=nosys.specs -Wl,--gc-sections -o $@

FREERTOS_KERNEL_SOURCES = $(FREERTOS)/tasks.c $(FREERTOS)/list.c

build/freertos-port.o: $(FREERTOS_PORT)/port.c benchmark/FreeRTOSConfig.h Makefile
	mkdir -p build
	"$(ARM_CC)" $(ARM_FLAGS) -mfloat-abi=softfp -mfpu=fpv5-d16 -DWORKLOAD_FREERTOS $(FREERTOS_INCLUDES) -c "$<" -o $@

build/workload-freertos$(WORKLOAD_SUFFIX)-ram.elf: benchmark/workload.c benchmark/FreeRTOSConfig.h $(FREERTOS_KERNEL_SOURCES) build/freertos-port.o $(STARTUP_SOURCES) build/ram.ld Makefile
	"$(ARM_CC)" $(ARM_FLAGS) $(WORKLOAD_FLAGS) -DWORKLOAD_FREERTOS $(FREERTOS_INCLUDES) $< $(FREERTOS_KERNEL_SOURCES) build/freertos-port.o $(STARTUP_SOURCES) \
	    -Tbuild/ram.ld --specs=nosys.specs -Wl,--gc-sections -o $@

build/slice-wheel$(SLICE_SUFFIX)-ram.elf: benchmark/slice.c $(KERNEL_SOURCES) $(KERNEL_HEADERS) $(STARTUP_SOURCES) build/ram.ld Makefile
	"$(ARM_CC)" $(ARM_FLAGS) $(SLICE_FLAGS) -falign-loops=16 -Iinclude $< $(KERNEL_SOURCES) $(STARTUP_SOURCES) \
	    -Tbuild/ram.ld --specs=nosys.specs -Wl,--gc-sections -o $@

build/slice-freertos$(SLICE_SUFFIX)-ram.elf: benchmark/slice.c benchmark/FreeRTOSConfig.h $(FREERTOS_KERNEL_SOURCES) build/freertos-port.o $(STARTUP_SOURCES) build/ram.ld Makefile
	"$(ARM_CC)" $(ARM_FLAGS) $(SLICE_FLAGS) -falign-loops=16 -DWORKLOAD_FREERTOS $(FREERTOS_INCLUDES) $< $(FREERTOS_KERNEL_SOURCES) build/freertos-port.o $(STARTUP_SOURCES) \
	    -Tbuild/ram.ld --specs=nosys.specs -Wl,--gc-sections -o $@

build/%.bin: build/%.elf
	"$(ARM_OBJCOPY)" -O binary $< $@
