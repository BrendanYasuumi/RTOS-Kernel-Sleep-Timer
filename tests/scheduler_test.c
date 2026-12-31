#include "scheduler.h"

#include <assert.h>
#include <stdio.h>

int main(void)
{
    struct task tasks[] = {
        {.priority = 1},
        {.priority = 3},
        {.priority = 3},
        {.priority = 0},
    };
    const size_t count = sizeof tasks / sizeof tasks[0];

    assert(scheduler_pick(tasks, count, count - 1) == 1);
    assert(scheduler_pick(tasks, count, 1) == 2);
    assert(scheduler_pick(tasks, count, 2) == 1);

    tasks[1].waiting_for_tick = true;
    assert(scheduler_pick(tasks, count, 1) == 2);
    tasks[2].waiting_for_tick = true;
    assert(scheduler_pick(tasks, count, 2) == 0);
    tasks[0].waiting_for_tick = true;
    assert(scheduler_pick(tasks, count, 0) == 3);

    scheduler_tick(tasks, count);
    assert(scheduler_pick(tasks, count, 3) == 1);

    assert(scheduler_pick(tasks, 0, 0) == 0);
    puts("scheduler tests passed");
    return 0;
}
