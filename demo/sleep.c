#include "rtos.h"

enum { STACK_WORDS = 128 };
static _Alignas(8) uint32_t high_stack[STACK_WORDS];
static _Alignas(8) uint32_t low_stack[STACK_WORDS];

volatile uint32_t sleep_checks;
volatile uint32_t sleep_error;
volatile uint32_t sleep_iterations;
volatile uint32_t sleep_elapsed[4];

__attribute__((noinline, noclone))
static _Noreturn void sleep_checkpoint(void)
{
    for (;;) {
        __asm volatile ("nop");
    }
}

static _Noreturn void fail(uint32_t error)
{
    sleep_error = error;
    sleep_checkpoint();
}

static void spinner(void *argument)
{
    (void)argument;
    for (;;) {
        ++sleep_iterations;
    }
}

static void sleeper(void *argument)
{
    (void)argument;
    const uint32_t delays[] = {1, 7, RTOS_MAX_SLEEP_TICKS, 3};
    if (rtos_sleep(0) || rtos_sleep(RTOS_MAX_SLEEP_TICKS + 1u)) {
        fail(1);
    }

    for (size_t index = 0; index < sizeof delays / sizeof delays[0]; ++index) {
        uint32_t before = sleep_iterations;
        uint32_t start = rtos_tick_count();
        if (!rtos_sleep(delays[index])) {
            fail(2);
        }
        uint32_t elapsed = rtos_tick_count() - start;
        sleep_elapsed[index] = elapsed;

        /* Sampling the start tick separately can straddle the next tick. */
        if (elapsed < delays[index] || elapsed > delays[index] + 1u) {
            fail(3);
        }
        if (delays[index] > 1 && sleep_iterations == before) {
            fail(4);
        }
        ++sleep_checks;
    }
    sleep_checkpoint();
}

int main(void)
{
    if (!rtos_add_task(spinner, NULL, low_stack, STACK_WORDS, 1) ||
        !rtos_add_task(sleeper, NULL, high_stack, STACK_WORDS, 2)) {
        fail(5);
    }
    rtos_start(RTOS_PREEMPTIVE);
}
