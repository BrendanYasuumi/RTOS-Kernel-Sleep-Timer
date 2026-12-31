# STM32 RTOS kernel

A preemptive real-time operating system (RTOS) kernel for the STM32
NUCLEO-H723ZG. It gives each task its own stack and runs the highest-priority
task that is ready. Tasks can sleep until a future timer tick, freeing the CPU
to run other tasks.

The project measures how much CPU time a timing wheel saves when scheduling
task wake-ups. The wheel puts each sleeper directly into a bucket for its
wake-up tick. The benchmark compares that insertion with FreeRTOS's sorted
list on the same STM32.

## Build and test

The bring-up demo toggles the green LED (PB0) every 250 interrupts from a
1 kHz SysTick. The CPU sleeps between interrupts.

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
to `rtos_yield()` requests PendSV. The handler saves the outgoing task's
registers, selects the next stack, and restores that task. The cooperative
demo requests switches only through `rtos_yield()`.

```sh
make cooperative
python3 tools/run_ram_test.py cooperative
```

The RAM test checks that the tasks alternate for 128 turns, that each
resumes 64 times, and that private stack values and registers R4–R11
survive each checked yield.

## Fixed-priority preemption

In preemptive mode the kernel runs the highest-priority ready task. A task
can block until the next SysTick with `rtos_wait_for_tick()`. When the tick
makes a higher-priority task ready, the handler requests PendSV and the
existing context switch restores the higher-priority task. Tasks at equal
priority can rotate by yielding.

```sh
make test preemptive
python3 tools/run_ram_test.py preemptive
```

The host test checks ready-task selection, priority order, and the tick
wake-up. The RAM demo checks that the high-priority task repeatedly wakes
while the low-priority task is spinning without yielding.

## Timed sleep

`rtos_sleep(ticks)` accepts delays from 1 to 255 ticks in preemptive mode.
The kernel appends the task to one of 256 buckets indexed by its wake tick.
SysTick advances the wheel and makes the tasks in the due bucket ready.
The bucket array costs 2 KiB on the STM32. A task that becomes ready can
preempt a lower-priority task.

```sh
make test sleep
python3 tools/run_ram_test.py sleep
```

Host tests cover shared wake ticks, bucket reuse, counter wraparound, and
invalid delays. The RAM demo checks 1-, 7-, 255-, and 3-tick sleeps while a
lower-priority task spins. Timing is measured in scheduler ticks.

## Sleep queue benchmark

```sh
make benchmark
python3 tools/run_ram_test.py benchmark
```

The benchmark links the production wheel insert routine and the unmodified
`vListInsert()` from FreeRTOS Kernel V10.6.2 in STM32CubeH7 1.13.1. It prepares
equivalent queues, then uses the Cortex-M7 DWT cycle counter to measure one
insertion at a time. It alternates measurement order, verifies the inserted
entries, and reports the median of 32 samples per case. Raw samples are saved
in `build/benchmark-results.bin`.

On the NUCLEO-H723ZG, the same medians were observed in two RAM runs:

| Existing entries | New entry position | FreeRTOS cycles | Timing wheel cycles |
| ---: | :--- | ---: | ---: |
| 0 | Empty | 47 | 42 |
| 3 | Back | 65.5 | 37 |
| 8 | Back | 85.5 | 37 |
| 31 | Front | 53.5 | 37 |
| 31 | Middle | 113.5 | 37 |
| 31 | Back | 177.5 | 37 |

The benchmark uses synthetic queue entries, including loads beyond the current
kernel's task limit. Cycles include the measurement wrapper. The timed region
covers insertion only and excludes task blocking, wake-up, and context
switching.

## Live task handoff benchmark

The benchmark compares the timing wheel, a sorted-list control in the same
kernel, and stock FreeRTOS V10.6.2 on the NUCLEO-H723ZG at a 1 kHz tick.
A high-priority task starts a cycle measurement and requests a 19-tick
sleep. The lowest-priority task stops the measurement when it runs. This
includes insertion, ready-task selection, context switching, and any
higher-priority worker jobs that run before the lowest-priority task.

Set the application task count when building and running the workload:

```sh
make workload WORKLOAD_TASKS=16
python3 tools/run_ram_test.py workload-wheel --tasks 16
python3 tools/run_ram_test.py workload-sorted --tasks 16
python3 tools/run_ram_test.py workload-freertos --tasks 16
```

The expanded benchmark has two measurement tasks and adds periodic workers
to reach each requested count. Counts exclude the idle task. Each worker
runs the same integer filter at a fixed period between 7 and 17 ticks,
depending on its channel. The benchmark builds size the task table and
static stacks for the requested count. Other kernel builds default to
four application tasks.

Each cell below reports median / p99 handoff cycles over 256 samples.
Completed worker jobs and the final worker output checksum matched across
the three builds at each load. The four- and 31-task cases repeated
with the same reported medians and p99 values.

| Live application tasks | Timing wheel | Sorted list, same kernel | FreeRTOS | Worker jobs per build |
| ---: | ---: | ---: | ---: | ---: |
| 2 | 397 / 408 | 413 / 413 | 510 / 535 | 0 |
| 4 | 393 / 1738 | 441 / 1828 | 507 / 1852 | 1,074 |
| 8 | 458 / 4531 | 516 / 4792 | 603 / 3404 | 2,903 |
| 16 | 2013 / 9395 | 2386 / 10522 | 1560 / 6123 | 6,522 |
| 31 | 4075 / 20409 | 5292 / 23967 | 2632 / 11254 | 13,066 |

The timing wheel lowered median handoff time relative to the same-kernel
sorted list at every tested count. FreeRTOS had lower median handoff time
at 16 and 31 tasks and lower p99 at 8, 16, and 31 tasks. At 31 tasks, the
timing-wheel image used 1,920 more bytes of linked data and BSS than the
sorted-list control. That figure includes the benchmark and static stacks.

The runner saves raw cycles and worker-interference flags in the
corresponding `build/workload-*-results.bin` files.
