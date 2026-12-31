#include "scheduler.h"

task_bits_t scheduler_prepare(struct task *tasks, size_t count)
{
    for (size_t index = 1; index < count; ++index) {
        struct task task = tasks[index];
        size_t slot = index;
        while (slot > 0 && tasks[slot - 1].priority > task.priority) {
            tasks[slot] = tasks[slot - 1];
            --slot;
        }
        tasks[slot] = task;
    }

    task_bits_t ready = 0;
    for (size_t first = 0; first < count;) {
        size_t end = first;
        task_bits_t peers = 0;
        do {
            tasks[end].bit = (task_bits_t)1 << end;
            peers |= tasks[end].bit;
            ++end;
        } while (end < count && tasks[end].priority == tasks[first].priority);
        for (size_t index = first; index < end; ++index) {
            tasks[index].peers = peers;
        }
        ready |= peers;
        first = end;
    }
    return ready;
}
