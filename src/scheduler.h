#ifndef SCHEDULER_H
#define SCHEDULER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "rtos.h"

#ifndef RTOS_MAX_TASKS
#define RTOS_MAX_TASKS 4u
#endif

_Static_assert(RTOS_MAX_TASKS > 0 && RTOS_MAX_TASKS < 64u,
               "Up to 63 application tasks and idle fit in the task bitmap");

#if RTOS_MAX_TASKS > 31
typedef uint64_t task_bits_t;
enum { SCHEDULER_MAX_TASKS = 64 };
#else
typedef uint32_t task_bits_t;
enum { SCHEDULER_MAX_TASKS = 32 };
#endif

enum { SLEEP_WHEEL_SLOTS = RTOS_MAX_SLEEP_TICKS + 1u };

struct task {
    uint32_t *stack;
    unsigned priority;
    task_bits_t bit;
    task_bits_t peers;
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
    task_bits_t buckets[SLEEP_WHEEL_SLOTS];
#endif
};

/* Sort by priority at startup, retaining registration order within a priority.
 * Returns the initial ready set. The port provides an always-ready idle task. */
task_bits_t scheduler_prepare(struct task *tasks, size_t count);

/* Cortex-M7 counts zeros in a 32-bit register. Check the appropriate
 * half first when the configured task table spans two words. */
static inline size_t highest_task_bit(task_bits_t bits)
{
#if RTOS_MAX_TASKS > 31
    uint32_t upper = (uint32_t)(bits >> 32);
    if (upper != 0) {
        return 63u - (unsigned)__builtin_clz(upper);
    }
#endif
    return 31u - (unsigned)__builtin_clz((uint32_t)bits);
}

static inline size_t lowest_task_bit(task_bits_t bits)
{
    uint32_t lower = (uint32_t)bits;
#if RTOS_MAX_TASKS > 31
    if (lower == 0) {
        return 32u + (unsigned)__builtin_ctz((uint32_t)(bits >> 32));
    }
#endif
    return (unsigned)__builtin_ctz(lower);
}

static inline size_t scheduler_pick(const struct task *tasks, task_bits_t ready,
                                    size_t current)
{
    size_t highest = highest_task_bit(ready);
    task_bits_t peers = ready & tasks[highest].peers;
    if ((peers & (peers - 1u)) == 0) {
        return highest;
    }

    /* Prefer the next peer after current, wrapping to the first if needed. */
    task_bits_t after_current = peers & ~(tasks[current].bit | (tasks[current].bit - 1u));
    return lowest_task_bit(after_current != 0 ? after_current : peers);
}

/* Queue a prevalidated wake tick less than one revolution ahead. */
void sleep_queue_insert(struct sleep_wheel *wheel, struct task *task, uint32_t wake_tick);
task_bits_t scheduler_tick(struct sleep_wheel *wheel);

#endif
