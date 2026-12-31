#include "scheduler.h"

/* Alternate backend for the workload benchmark. The scheduler and port are
 * identical to the wheel build. All outstanding delays fit within 255 ticks. */
void sleep_queue_insert(struct sleep_wheel *queue, struct task *task, uint32_t wake_tick)
{
    struct task **link = &queue->head;
    uint32_t now = queue->tick;
    uint32_t delay = wake_tick - now;
    while (*link != NULL && ((*link)->wake_tick - now) <= delay) {
        link = &(*link)->sleep_next;
    }
    task->wake_tick = wake_tick;
    task->sleep_next = *link;
    *link = task;
}

task_bits_t scheduler_tick(struct sleep_wheel *queue)
{
    uint32_t tick = queue->tick + 1u;
    queue->tick = tick;
    task_bits_t due = 0;
    while (queue->head != NULL && queue->head->wake_tick == tick) {
        struct task *task = queue->head;
        queue->head = task->sleep_next;
        task->sleep_next = NULL;
        due |= task->bit;
    }
    return due;
}
