#include "scheduler.h"

#include <assert.h>
#include <stdio.h>

static void test_priority_and_shared_wake_tick(void)
{
    struct sleep_wheel wheel = {0};
    struct task tasks[] = {
        {.priority = 3},
        {.priority = 1},
        {.priority = 3},
        {.priority = 0},
    };
    uint32_t ready = scheduler_prepare(tasks, 4);
    assert(tasks[0].priority == 0 && tasks[1].priority == 1);
    assert(scheduler_pick(tasks, ready, 3) == 2);
    assert(scheduler_pick(tasks, ready, 2) == 3);
    assert(scheduler_pick(tasks, ready, 3) == 2);

    sleep_queue_insert(&wheel, &tasks[2], 3);
    sleep_queue_insert(&wheel, &tasks[3], 3);
    sleep_queue_insert(&wheel, &tasks[1], 1);
    ready &= ~(tasks[1].bit | tasks[2].bit | tasks[3].bit);
    assert(scheduler_pick(tasks, ready, 3) == 0);

    ready |= scheduler_tick(&wheel);
    assert(scheduler_pick(tasks, ready, 0) == 1);
    assert(scheduler_tick(&wheel) == 0);
    uint32_t due = scheduler_tick(&wheel);
    assert(due == (tasks[2].bit | tasks[3].bit));
    ready |= due;
    assert(scheduler_pick(tasks, ready, 1) == 2);
    assert(scheduler_pick(tasks, ready, 2) == 3);
}

static void test_high_bit_and_tick_wrap(void)
{
    struct sleep_wheel wheel = {.tick = UINT32_MAX};
    struct task tasks[SCHEDULER_MAX_TASKS] = {0};
    for (size_t index = 0; index < SCHEDULER_MAX_TASKS; ++index) {
        tasks[index].priority = (unsigned)index;
    }
    tasks[31].priority = tasks[30].priority;
    uint32_t ready = scheduler_prepare(tasks, SCHEDULER_MAX_TASKS);
    assert(ready == UINT32_MAX);
    assert(scheduler_pick(tasks, ready, 30) == 31);
    assert(scheduler_pick(tasks, ready, 31) == 30);

    sleep_queue_insert(&wheel, &tasks[1], 0);
    sleep_queue_insert(&wheel, &tasks[31], wheel.tick + RTOS_MAX_SLEEP_TICKS);
    assert(scheduler_tick(&wheel) == tasks[1].bit);
    assert(wheel.tick == 0);
    for (unsigned elapsed = 1; elapsed < RTOS_MAX_SLEEP_TICKS - 1; ++elapsed) {
        assert(scheduler_tick(&wheel) == 0);
    }
    assert(scheduler_tick(&wheel) == tasks[31].bit);
    sleep_queue_insert(&wheel, &tasks[30], wheel.tick + RTOS_MAX_SLEEP_TICKS);
    for (unsigned elapsed = 1; elapsed < RTOS_MAX_SLEEP_TICKS; ++elapsed) {
        assert(scheduler_tick(&wheel) == 0);
    }
    assert(scheduler_tick(&wheel) == tasks[30].bit);
}

int main(void)
{
    test_priority_and_shared_wake_tick();
    test_high_bit_and_tick_wrap();
    puts("ready bitmap and sleep queue tests passed");
    return 0;
}
