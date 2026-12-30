#ifndef COOPERATIVE_H
#define COOPERATIVE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef void (*coop_entry_t)(void *);

/* Register before starting. Stacks must be disjoint and 8-byte aligned. */
bool coop_add_task(coop_entry_t entry, void *argument, uint32_t *stack,
                   size_t words);

/* Start the first registered task. Task functions must not return. */
_Noreturn void coop_start(void);

/* Call from task context with interrupts enabled. */
void coop_yield(void);

#endif
