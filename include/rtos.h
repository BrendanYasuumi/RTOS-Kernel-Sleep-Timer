#ifndef RTOS_H
#define RTOS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef void (*rtos_entry_t)(void *);

enum rtos_mode { RTOS_COOPERATIVE, RTOS_PREEMPTIVE };

/* Register before starting. Priority 0 is reserved for the idle task. */
bool rtos_add_task(rtos_entry_t entry, void *argument, uint32_t *stack,
                   size_t words, unsigned priority);

/* Stacks must be disjoint and aligned to 8 bytes. Tasks must not return. */
_Noreturn void rtos_start(enum rtos_mode mode);

/* Call from task context with interrupts enabled. */
void rtos_yield(void);

/* In preemptive mode, block the current task until the next SysTick. */
bool rtos_wait_for_tick(void);

#endif
