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

bool scheduler_sleep(struct sleep_wheel *wheel, struct task *task, uint32_t ticks)
{
    if (ticks == 0 || ticks > RTOS_MAX_SLEEP_TICKS ||
        task->sleeping || task->priority == 0) {
        return false;
    }

    uint32_t wake_tick = wheel->tick + ticks;
    sleep_queue_insert(wheel, task, wake_tick);
    task->sleeping = true;
    return true;
}
