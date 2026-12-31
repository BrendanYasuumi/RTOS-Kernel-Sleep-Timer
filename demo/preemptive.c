#include "rtos.h"

enum { STACK_WORDS = 128, EXPECTED_WAKEUPS = 32 };
static _Alignas(8) uint32_t high_stack[STACK_WORDS];
static _Alignas(8) uint32_t low_stack[STACK_WORDS];

volatile uint32_t low_iterations;
volatile uint32_t wakeups;
volatile uint32_t preemption_error;

__attribute__((noinline, noclone))
static _Noreturn void preemption_checkpoint(void)
{
    for (;;) {
        __asm volatile ("nop");
    }
}

static _Noreturn void fail(uint32_t error)
{
    preemption_error = error;
    preemption_checkpoint();
}

static void low_task(void *argument)
{
    (void)argument;
    /* Only the timer can take the CPU back from this task. */
    for (;;) {
        ++low_iterations;
    }
}

static void high_task(void *argument)
{
    (void)argument;
    if (low_iterations != 0) {
        fail(1);
    }

    for (unsigned attempt = 0; attempt < 2 * EXPECTED_WAKEUPS; ++attempt) {
        uint32_t before = low_iterations;
        if (!rtos_wait_for_tick()) {
            fail(2);
        }
        /* A tick can arrive before PendSV lets the low-priority task run. */
        if (low_iterations != before && ++wakeups == EXPECTED_WAKEUPS) {
            preemption_checkpoint();
        }
    }
    fail(3);
}

int main(void)
{
    if (!rtos_add_task(low_task, NULL, low_stack, STACK_WORDS, 1) ||
        !rtos_add_task(high_task, NULL, high_stack, STACK_WORDS, 2)) {
        fail(4);
    }
    rtos_start(RTOS_PREEMPTIVE);
}
