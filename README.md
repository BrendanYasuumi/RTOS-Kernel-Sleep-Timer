# STM32 RTOS kernel

A preemptive real-time operating system (RTOS) kernel for the STM32
NUCLEO-H723ZG. It gives each task its own stack and runs the highest-priority
task that is ready. Tasks can sleep until a future timer tick, freeing the CPU
to run other tasks.

The project measures the cost of scheduling task wake-ups and handing off
the CPU. The kernel uses a timing wheel for sleepers and a bitmap to select
ready tasks. The benchmarks compare sleep-queue insertion and live task
handoffs with FreeRTOS on the same STM32.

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
priority can rotate by yielding. A ready bitmap ranks tasks by priority and
finds the highest ready entry without scanning the task table. Builds with
up to 31 application tasks use one 32-bit word. A build with 32–63
application tasks uses two words, including space for the idle task.
Equal-priority tasks keep registration order when taking turns.

```sh
make test preemptive
python3 tools/run_ram_test.py preemptive
```

The host test checks ready-task selection, priority order, and the tick
wake-up. The RAM demo checks that the high-priority task repeatedly wakes
while the low-priority task is spinning without yielding.

## Timed sleep

`rtos_sleep(ticks)` accepts delays from 1 to 255 ticks in preemptive mode.
The kernel sets the task's bit in one of 256 buckets indexed by its wake
tick. SysTick merges the due bucket into the ready bitmap in one operation.
The bucket array occupies 1 KiB in one-word builds and 2 KiB in two-word
builds. A task that becomes ready can preempt a lower-priority task.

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

Median cycles on the NUCLEO-H723ZG:

| Existing entries | New entry position | FreeRTOS cycles | Timing wheel cycles |
| ---: | :--- | ---: | ---: |
| 0 | Empty | 47 | 39 |
| 3 | Back | 96.5 | 37.5 |
| 8 | Back | 161.5 | 37.5 |
| 31 | Front | 58.5 | 38 |
| 31 | Middle | 252.5 | 38 |
| 31 | Back | 460.5 | 37.5 |

The insertion benchmark uses synthetic entries. Cycles include the
measurement wrapper. The timed region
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

Each cell reports median / p99 handoff cycles over 256 samples. All three
builds use the same 16-byte loop alignment for the shared workload. Completed
worker job counts and final checksums matched across the three builds at
each load.

| Live application tasks | Timing wheel | Sorted list, same kernel | FreeRTOS | Worker jobs per build |
| ---: | ---: | ---: | ---: | ---: |
| 2 | 300 / 300 | 280 / 280 | 494 / 494 | 0 |
| 4 | 284 / 1500 | 308 / 1527 | 607 / 2011 | 1,074 |
| 8 | 276 / 3816 | 361 / 4086 | 530 / 4724 | 2,903 |
| 16 | 951 / 4353 | 1317.5 / 5321 | 1521 / 6139 | 6,522 |
| 31 | 1629 / 7758 | 2840 / 11319 | 2647 / 11327 | 13,066 |

The wheel build had lower median and p99 handoff latency than FreeRTOS at
every tested count. The 31-task timing-wheel and FreeRTOS results repeated.
Rebuilding the previous kernel (commit `613a648`) with the same workload
loop alignment gave 3,270 median and 15,220 p99 cycles at 31 tasks. The
optimized kernel measured 1,629 median and 7,758 p99 cycles for the same
job count and checksum.

The same-kernel sorted-list control was slightly
faster at two tasks and slower at the higher task counts. At 31 tasks,
the timing-wheel image used 22,100 bytes of linked data and BSS, 768
bytes more than the sorted-list control. That figure includes the
benchmark and static stacks.

The runner saves raw cycles and worker-interference flags in the
corresponding `build/workload-*-results.bin` files.

### More than 31 application tasks

FreeRTOS's optimized priority selection uses up to 32 priority levels.
Multiple tasks can share a level. To compare larger workloads, all three
builds assign distinct priorities to the measurement tasks and share the
29 intermediate priorities among the workers. SysTick and the worker
periods use the same configuration in all builds.

```sh
make test workload WORKLOAD_TASKS=63
python3 tools/run_ram_test.py workload-wheel --tasks 63
python3 tools/run_ram_test.py workload-sorted --tasks 63
python3 tools/run_ram_test.py workload-freertos --tasks 63
```

| Live application tasks | Timing wheel | Sorted list, same kernel | FreeRTOS | Worker jobs per build |
| ---: | ---: | ---: | ---: | ---: |
| 31 | 1629 / 7758 | 2840 / 11319 | 2647 / 11327 | 13,066 |
| 32 | 1696 / 8696 | 2107 / 9962 | 2645 / 12274 | 13,372 |
| 48 | 3155 / 12292 | 3977.5 / 14926 | 4866 / 17962 | 20,422 |
| 63 | 3864.5 / 16670 | 5408.5 / 21342 | 6342 / 24981 | 27,088 |

The figures are median / p99 handoff cycles over 256 samples. The 31-task
row uses the one-word build and distinct task priorities. The 32-, 48-,
and 63-task rows use shared worker priorities. Job counts and final
checksums matched at each task count. At 63 tasks, linked data and BSS
occupied 40,924 bytes for the wheel build, 39,388 bytes for its
sorted-list control, and 43,192 bytes for FreeRTOS. These figures include
the application, static stacks, and measurement buffers.

## Optional time slicing

Set `TIME_SLICING=1` for the benchmark builds to rotate ready tasks of the
same priority at tick boundaries. The kernel passes this build option as
`RTOS_TIME_SLICING`, which defaults to 0. A higher-priority wake-up still
takes precedence. The FreeRTOS build uses the same setting.

```sh
make slice-test TIME_SLICING=1
python3 tools/run_ram_test.py slice-wheel --time-slicing
python3 tools/run_ram_test.py slice-freertos --time-slicing

make workload WORKLOAD_TASKS=63 TIME_SLICING=1
python3 tools/run_ram_test.py workload-wheel --tasks 63 --time-slicing
python3 tools/run_ram_test.py workload-freertos --tasks 63 --time-slicing
```

The fairness test runs two CPU-bound peers and a higher-priority monitor
that blocks for 240 ticks. Neither peer yields. With slicing off, one
peer got all the work on both kernels. With slicing on, the results were:

| Kernel | Iterations, A / B | Observed turns, A / B |
| :--- | ---: | ---: |
| Timing wheel | 1,275,328 / 1,275,322 | 119 / 120 |
| FreeRTOS | 1,272,630 / 1,272,948 | 119 / 120 |

The filter workload measures sleep-to-observer handoff separately:

| Application tasks | Timing wheel median / p99 | FreeRTOS median / p99 |
| ---: | ---: | ---: |
| 4 | 263 / 1,478 cycles | 601 / 2,008 cycles |
| 63 | 3,819.5 / 16,530 cycles | 6,319.5 / 24,881 cycles |

Both 63-task builds completed 27,088 background jobs with matching
checksums. The CPU-bound fairness test demonstrates periodic rotation.
The filter workers block frequently, so the handoff results describe
performance with the policy enabled for that workload.
