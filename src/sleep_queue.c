#include "scheduler.h"

_Static_assert((SLEEP_WHEEL_SLOTS & (SLEEP_WHEEL_SLOTS - 1u)) == 0,
               "The sleep wheel must have a power-of-two number of slots");

void sleep_wheel_insert(struct sleep_wheel *wheel, struct task *task, uint32_t wake_tick)
{
    struct sleep_bucket *bucket =
        &wheel->buckets[wake_tick & (SLEEP_WHEEL_SLOTS - 1u)];

    task->sleep_next = NULL;
    if (bucket->tail == NULL) {
        bucket->head = task;
    } else {
        bucket->tail->sleep_next = task;
    }
    bucket->tail = task;
}

void scheduler_tick(struct sleep_wheel *wheel)
{
    uint32_t tick = wheel->tick + 1u;
    wheel->tick = tick;
    struct sleep_bucket *bucket =
        &wheel->buckets[tick & (SLEEP_WHEEL_SLOTS - 1u)];

    struct task *task = bucket->head;
    bucket->head = NULL;
    bucket->tail = NULL;
    while (task != NULL) {
        struct task *next = task->sleep_next;
        task->sleep_next = NULL;
        task->sleeping = false;
        task = next;
    }
}
