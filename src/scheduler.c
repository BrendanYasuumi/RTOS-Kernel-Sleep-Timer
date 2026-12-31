#include "scheduler.h"

size_t scheduler_pick(const struct task *tasks, size_t count, size_t current)
{
    size_t next = count;
    for (size_t step = 0; step < count; ++step) {
        if (++current >= count) {
            current = 0;
        }
        if (!tasks[current].waiting_for_tick &&
            (next == count || tasks[current].priority > tasks[next].priority)) {
            next = current;
        }
    }
    return next;
}

void scheduler_tick(struct task *tasks, size_t count)
{
    for (size_t index = 0; index < count; ++index) {
        tasks[index].waiting_for_tick = false;
    }
}
