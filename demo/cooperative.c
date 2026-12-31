#include "rtos.h"

#include "stm32h7xx.h"

enum { STACK_WORDS = 128, ROUNDS = 64 };
static _Alignas(8) uint32_t stacks[2][STACK_WORDS];
static unsigned task_ids[2] = {0, 1};

volatile uint32_t turns;
volatile uint32_t resumes[2];
volatile uint32_t cooperative_error;

bool yield_preserves_registers(uint32_t seed);

/* The hardware test stops here on success or on a detected error. */
__attribute__((noinline, noclone))
static _Noreturn void cooperative_checkpoint(void)
{
    for (;;) {
        __asm volatile ("nop");
    }
}

static _Noreturn void fail(uint32_t error)
{
    cooperative_error = error;
    cooperative_checkpoint();
}

static void check_task(void *argument)
{
    const unsigned id = *(unsigned *)argument;
    const uint32_t seed = id == 0 ? UINT32_C(0x12345670) : UINT32_C(0x98765430);
    volatile uint32_t stack_value = seed;
    uintptr_t stack_start = (uintptr_t)stacks[id];
    uintptr_t stack_end = stack_start + sizeof stacks[id];
    if ((uintptr_t)&stack_value < stack_start ||
        (uintptr_t)&stack_value >= stack_end) {
        fail(1);
    }

    for (unsigned round = 0; round < ROUNDS; ++round) {
        if (turns != 2u * round + id) {
            fail(2);
        }

        ++turns;
        if (!yield_preserves_registers(seed)) {
            fail(3);
        }
        if (stack_value != seed + round) {
            fail(4);
        }

        ++stack_value;
        ++resumes[id];
    }

    while (resumes[id ^ 1u] < ROUNDS) {
        rtos_yield();
    }
    cooperative_checkpoint();
}

int main(void)
{
    for (unsigned id = 0; id < 2; ++id) {
        if (!rtos_add_task(check_task, &task_ids[id], stacks[id], STACK_WORDS, 1)) {
            fail(5);
        }
    }
    rtos_start(RTOS_COOPERATIVE);
}
