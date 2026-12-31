#ifndef BENCHMARK_FREERTOS_CONFIG_H
#define BENCHMARK_FREERTOS_CONFIG_H

/* Only the stock list implementation is linked into the benchmark. */
#define configUSE_PREEMPTION 1
#define configUSE_16_BIT_TICKS 0
#define configMAX_PRIORITIES 32
#define configMINIMAL_STACK_SIZE 128
#define configUSE_IDLE_HOOK 0
#define configUSE_TICK_HOOK 0
#define configMAX_SYSCALL_INTERRUPT_PRIORITY 0x50

#endif
