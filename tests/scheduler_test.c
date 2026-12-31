#include "scheduler.h"

#include <assert.h>
#include <stdio.h>

static void test_priority_and_shared_wake_tick(void)
{
    struct sleep_wheel wheel = {0};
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

    assert(scheduler_sleep(&wheel, &tasks[1], 3));
    assert(scheduler_pick(tasks, count, 1) == 2);
    assert(scheduler_sleep(&wheel, &tasks[2], 3));
    assert(scheduler_pick(tasks, count, 2) == 0);
    assert(scheduler_sleep(&wheel, &tasks[0], 1));
    assert(scheduler_pick(tasks, count, 0) == 3);

    scheduler_tick(&wheel);
    assert(scheduler_pick(tasks, count, 3) == 0);
    scheduler_tick(&wheel);
    assert(scheduler_pick(tasks, count, 0) == 0);
    scheduler_tick(&wheel);
    assert(scheduler_pick(tasks, count, 0) == 1);
    assert(scheduler_pick(tasks, count, 1) == 2);
    assert(tasks[1].sleep_next == NULL && tasks[2].sleep_next == NULL);

    /* After the wheel loops, the drained bucket can be reused. */
    scheduler_tick(&wheel);
    assert(scheduler_sleep(&wheel, &tasks[2], RTOS_MAX_SLEEP_TICKS));
    for (unsigned elapsed = 1; elapsed < RTOS_MAX_SLEEP_TICKS; ++elapsed) {
        scheduler_tick(&wheel);
        assert(tasks[2].sleeping);
    }
    scheduler_tick(&wheel);
    assert(!tasks[2].sleeping);
}

static void test_wraparound_and_delay_limits(void)
{
    struct sleep_wheel wheel = {.tick = UINT32_MAX};
    struct task idle = {.priority = 0};
    struct task short_sleep = {.priority = 1};
    struct task long_sleep = {.priority = 2};

    assert(!scheduler_sleep(&wheel, &idle, 1));
    assert(!scheduler_sleep(&wheel, &short_sleep, 0));
    assert(!scheduler_sleep(&wheel, &short_sleep, RTOS_MAX_SLEEP_TICKS + 1));
    assert(scheduler_sleep(&wheel, &short_sleep, 1));
    assert(!scheduler_sleep(&wheel, &short_sleep, 2));
    assert(scheduler_sleep(&wheel, &long_sleep, RTOS_MAX_SLEEP_TICKS));

    scheduler_tick(&wheel);
    assert(wheel.tick == 0 && !short_sleep.sleeping);
    for (unsigned elapsed = 1; elapsed < RTOS_MAX_SLEEP_TICKS - 1; ++elapsed) {
        scheduler_tick(&wheel);
        assert(long_sleep.sleeping);
    }
    scheduler_tick(&wheel);
    assert(!long_sleep.sleeping);
}

int main(void)
{
    test_priority_and_shared_wake_tick();
    test_wraparound_and_delay_limits();
    puts("scheduler and sleep wheel tests passed");
    return 0;
}
