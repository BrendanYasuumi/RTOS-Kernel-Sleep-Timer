# STM32 RTOS kernel

The NUCLEO-H723ZG bring-up demo toggles the green LED (PB0) every 250
interrupts from a 1 kHz SysTick. The CPU sleeps between interrupts.

## Build and test

Install the Arm GNU toolchain and STM32CubeH7. The Makefile looks for the
compiler on PATH or in STM32CubeIDE and uses the local STM32CubeH7 1.13.1
package by default. Override `ARM_CC` or `CUBE_H7` for other installations.

```sh
make firmware ram-demo
python3 tools/run_ram_test.py
```

The test uses STM32CubeIDE's ST-Link tools to run the image from RAM and
checks for three LED transitions after 750 interrupts. It resets the board
afterward. The flash image is built at `build/bringup.bin`.

## Cooperative switching

Two tasks use separate process stacks and run in registration order. A call
to `coop_yield()` requests PendSV. The handler saves the outgoing task's
registers, selects the next stack, and restores that task. The cooperative
demo requests switches only through `coop_yield()`.

```sh
make cooperative
python3 tools/run_ram_test.py cooperative
```

The RAM test checks that the tasks alternate for 128 turns, that each
resumes 64 times, and that private stack values and registers R4–R11
survive each checked yield.
