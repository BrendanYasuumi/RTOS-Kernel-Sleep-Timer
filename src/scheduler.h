#ifndef SCHEDULER_H
#define SCHEDULER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "rtos.h"

struct task {
    uint32_t *stack;
    unsigned priority;
    bool sleeping;
    struct task *sleep_next;
#ifdef RTOS_BENCH_SORTED
    uint32_t wake_tick;
#endif
};

enum { SLEEP_WHEEL_SLOTS = RTOS_MAX_SLEEP_TICKS + 1u };

struct sleep_bucket {
    struct task *head;
    struct task *tail;
};

struct sleep_wheel {
    volatile uint32_t tick;
#ifdef RTOS_BENCH_SORTED
    struct task *head;
#else
    struct sleep_bucket buckets[SLEEP_WHEEL_SLOTS];
#endif
};

/* Returns count if no task is ready. Starts after current to rotate ties. */
size_t scheduler_pick(const struct task *tasks, size_t count, size_t current);
/* The port serializes calls that change the wheel or task states. */
bool scheduler_sleep(struct sleep_wheel *wheel, struct task *task, uint32_t ticks);
/* Queue a prevalidated wake tick less than one revolution ahead. */
void sleep_queue_insert(struct sleep_wheel *wheel, struct task *task, uint32_t wake_tick);
void scheduler_tick(struct sleep_wheel *wheel);

#endif
