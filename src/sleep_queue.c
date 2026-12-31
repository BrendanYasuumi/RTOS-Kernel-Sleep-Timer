#include "scheduler.h"

_Static_assert((SLEEP_WHEEL_SLOTS & (SLEEP_WHEEL_SLOTS - 1u)) == 0,
               "The sleep wheel must have a power-of-two number of slots");

void sleep_queue_insert(struct sleep_wheel *wheel, struct task *task, uint32_t wake_tick)
{
    wheel->buckets[wake_tick & (SLEEP_WHEEL_SLOTS - 1u)] |= task->bit;
}

task_bits_t scheduler_tick(struct sleep_wheel *wheel)
{
    uint32_t tick = wheel->tick + 1u;
    wheel->tick = tick;
    task_bits_t *bucket = &wheel->buckets[tick & (SLEEP_WHEEL_SLOTS - 1u)];
    task_bits_t due = *bucket;
    *bucket = 0;
    return due;
}
