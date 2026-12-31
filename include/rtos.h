#ifndef RTOS_H
#define RTOS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef void (*rtos_entry_t)(void *);

#define RTOS_MAX_SLEEP_TICKS 255u

enum rtos_mode { RTOS_COOPERATIVE, RTOS_PREEMPTIVE };

/* Register before starting. Priority 0 is reserved for the idle task. */
bool rtos_add_task(rtos_entry_t entry, void *argument, uint32_t *stack,
                   size_t words, unsigned priority);

/* Stacks must be disjoint and aligned to 8 bytes. Tasks must not return. */
_Noreturn void rtos_start(enum rtos_mode mode);

/* Call from task context with interrupts enabled. */
void rtos_yield(void);

/* Block the current task for 1–RTOS_MAX_SLEEP_TICKS in preemptive mode. */
bool rtos_sleep(uint32_t ticks);
uint32_t rtos_tick_count(void);

/* Block until the next SysTick. */
bool rtos_wait_for_tick(void);

#endif
