#ifndef SCHEDULER_H
#define SCHEDULER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "rtos.h"

enum { SCHEDULER_MAX_TASKS = 32, SLEEP_WHEEL_SLOTS = RTOS_MAX_SLEEP_TICKS + 1u };

struct task {
    uint32_t *stack;
    unsigned priority;
    uint32_t bit;
    uint32_t peers;
#ifdef RTOS_BENCH_SORTED
    struct task *sleep_next;
    uint32_t wake_tick;
#endif
};

struct sleep_wheel {
    volatile uint32_t tick;
#ifdef RTOS_BENCH_SORTED
    struct task *head;
#else
    uint32_t buckets[SLEEP_WHEEL_SLOTS];
#endif
};

/* Sort by priority at startup, retaining registration order within a priority.
 * Returns the initial ready set. The port provides an always-ready idle task. */
uint32_t scheduler_prepare(struct task *tasks, size_t count);

static inline size_t scheduler_pick(const struct task *tasks, uint32_t ready,
                                    size_t current)
{
    size_t highest = 31u - (unsigned)__builtin_clz(ready);
    uint32_t peers = ready & tasks[highest].peers;
    if ((peers & (peers - 1u)) == 0) {
        return highest;
    }

    /* Prefer the next peer after current, wrapping to the first if needed. */
    uint32_t after_current = peers & ~(tasks[current].bit | (tasks[current].bit - 1u));
    return (unsigned)__builtin_ctz(after_current != 0 ? after_current : peers);
}

/* Queue a prevalidated wake tick less than one revolution ahead. */
void sleep_queue_insert(struct sleep_wheel *wheel, struct task *task, uint32_t wake_tick);
uint32_t scheduler_tick(struct sleep_wheel *wheel);

#endif
