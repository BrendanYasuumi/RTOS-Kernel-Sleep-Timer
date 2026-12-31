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
    task_bits_t ready = scheduler_prepare(tasks, 4);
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
    task_bits_t due = scheduler_tick(&wheel);
    assert(due == (tasks[2].bit | tasks[3].bit));
    ready |= due;
    assert(scheduler_pick(tasks, ready, 1) == 2);
    assert(scheduler_pick(tasks, ready, 2) == 3);
}

static void test_high_bit_and_tick_wrap(void)
{
    struct sleep_wheel wheel = {.tick = UINT32_MAX};
    struct task tasks[SCHEDULER_MAX_TASKS] = {0};
    const size_t last = SCHEDULER_MAX_TASKS - 1;
    for (size_t index = 0; index <= last; ++index) {
        tasks[index].priority = (unsigned)index;
    }
    tasks[last].priority = tasks[last - 1].priority;
    task_bits_t ready = scheduler_prepare(tasks, SCHEDULER_MAX_TASKS);
    assert(ready == ~(task_bits_t)0);
    assert(scheduler_pick(tasks, ready, last - 1) == last);
    assert(scheduler_pick(tasks, ready, last) == last - 1);

    sleep_queue_insert(&wheel, &tasks[1], 0);
    sleep_queue_insert(&wheel, &tasks[last], wheel.tick + RTOS_MAX_SLEEP_TICKS);
    assert(scheduler_tick(&wheel) == tasks[1].bit);
    assert(wheel.tick == 0);
    for (unsigned elapsed = 1; elapsed < RTOS_MAX_SLEEP_TICKS - 1; ++elapsed) {
        assert(scheduler_tick(&wheel) == 0);
    }
    assert(scheduler_tick(&wheel) == tasks[last].bit);
    sleep_queue_insert(&wheel, &tasks[last - 1], wheel.tick + RTOS_MAX_SLEEP_TICKS);
    for (unsigned elapsed = 1; elapsed < RTOS_MAX_SLEEP_TICKS; ++elapsed) {
        assert(scheduler_tick(&wheel) == 0);
    }
    assert(scheduler_tick(&wheel) == tasks[last - 1].bit);
}

#if RTOS_MAX_TASKS > 31
static void test_peers_and_wakeup_across_words(void)
{
    struct task tasks[33] = {0};
    struct sleep_wheel wheel = {0};
    tasks[31].priority = tasks[32].priority = 1;
    task_bits_t ready = scheduler_prepare(tasks, 33);

    assert(scheduler_pick(tasks, ready, 30) == 31);
    assert(scheduler_pick(tasks, ready, 31) == 32);
    assert(scheduler_pick(tasks, ready, 32) == 31);
    assert(scheduler_pick(tasks, ready & ~tasks[32].bit, 32) == 31);
    assert(scheduler_pick(tasks, ready & ~tasks[31].bit, 31) == 32);

    sleep_queue_insert(&wheel, &tasks[31], 1);
    sleep_queue_insert(&wheel, &tasks[32], 1);
    assert(scheduler_tick(&wheel) == (tasks[31].bit | tasks[32].bit));
    assert(scheduler_tick(&wheel) == 0);
}
#endif

int main(void)
{
    test_priority_and_shared_wake_tick();
    test_high_bit_and_tick_wrap();
#if RTOS_MAX_TASKS > 31
    test_peers_and_wakeup_across_words();
#endif
    puts("ready bitmap and sleep queue tests passed");
    return 0;
}
