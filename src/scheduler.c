#include "scheduler.h"

size_t scheduler_pick(const struct task *tasks, size_t count, size_t current)
{
    size_t next = count;
    for (size_t step = 0; step < count; ++step) {
        if (++current >= count) {
            current = 0;
        }
        if (!tasks[current].sleeping &&
            (next == count || tasks[current].priority > tasks[next].priority)) {
            next = current;
        }
    }
    return next;
}

_Static_assert((SLEEP_WHEEL_SLOTS & (SLEEP_WHEEL_SLOTS - 1u)) == 0,
               "The sleep wheel must have a power-of-two number of slots");

bool scheduler_sleep(struct sleep_wheel *wheel, struct task *task, uint32_t ticks)
{
    if (ticks == 0 || ticks > RTOS_MAX_SLEEP_TICKS ||
        task->sleeping || task->priority == 0) {
        return false;
    }

    uint32_t wake_tick = wheel->tick + ticks;
    struct sleep_bucket *bucket =
        &wheel->buckets[wake_tick & (SLEEP_WHEEL_SLOTS - 1u)];

    task->sleep_next = NULL;
    if (bucket->tail == NULL) {
        bucket->head = task;
    } else {
        bucket->tail->sleep_next = task;
    }
    bucket->tail = task;
    task->sleeping = true;
    return true;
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
