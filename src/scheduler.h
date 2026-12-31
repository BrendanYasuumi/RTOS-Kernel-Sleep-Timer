#ifndef SCHEDULER_H
#define SCHEDULER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

struct task {
    uint32_t *stack;
    unsigned priority;
    bool waiting_for_tick;
};

/* Returns count if no task is ready. Starts after current to rotate ties. */
size_t scheduler_pick(const struct task *tasks, size_t count, size_t current);
void scheduler_tick(struct task *tasks, size_t count);

#endif
