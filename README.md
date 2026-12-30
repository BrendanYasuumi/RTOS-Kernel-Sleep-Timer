# STM32 RTOS kernel

## Milestone 1 — board bring-up

This milestone establishes the timer and hardware test path on the
NUCLEO-H723ZG. SysTick interrupts at 1 kHz. Every 250 interrupts, its handler
toggles the green LED on PB0. The CPU waits for an interrupt between ticks.

In [the demo](demo/bringup.c), follow `main()` through the vector table setup,
GPIO configuration, and SysTick setup. Then follow `SysTick_Handler()` to see
where the kernel will advance time in a later milestone. The debugger stays
connected during sleep when it is attached.

### Build and verify

The Makefile defaults to STM32CubeH7 v1.13.1 in the local STM32Cube repository.
The ARM toolchain can come from the PATH or from STM32CubeIDE. Set `CUBE_H7`
or `ARM_CC` to override those defaults.

```sh
make firmware ram-demo
python3 tools/run_ram_test.py
```

The debugger loads the RAM image, checks for exactly three LED transitions
after 750 SysTick interrupts, and returns the board to its normal boot path
by resetting it. The test leaves flash untouched. The flash image is also
built at `build/bringup.bin`.

### Milestones

- [x] Bring up the board, GPIO, SysTick, and the hardware test path.
- [ ] Give two tasks separate stacks and verify cooperative context switching.
- [ ] Add fixed-priority preemption and verify that a ready task interrupts a
  lower-priority task that never yields.
- [ ] Add the timing wheel and test expiry, simultaneous wake-ups, and wraparound.
- [ ] Benchmark sleep-queue insertion against stock FreeRTOS on the same board.
