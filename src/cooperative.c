#include "cooperative.h"

#include "stm32h7xx.h"

enum { MAX_TASKS = 4, FRAME_WORDS = 16, MIN_STACK_WORDS = 64 };

extern const uint32_t g_pfnVectors[];
static uint32_t *saved_stacks[MAX_TASKS];
static unsigned task_count;
static unsigned current_task;
static bool started;

static _Noreturn void stop(void)
{
    __disable_irq();
    for (;;) {
        __WFI();
    }
}

bool coop_add_task(coop_entry_t entry, void *argument, uint32_t *stack,
                   size_t words)
{
    if (started || task_count == MAX_TASKS || entry == NULL || stack == NULL ||
        ((uintptr_t)stack & 7u) != 0 || words < MIN_STACK_WORDS) {
        return false;
    }

    /* Build the same stack layout that PendSV and exception return restore. */
    uint32_t *frame = stack + (words & ~(size_t)1) - FRAME_WORDS;
    for (unsigned index = 0; index < FRAME_WORDS; ++index) {
        frame[index] = 0;
    }
    frame[8] = (uint32_t)(uintptr_t)argument;         /* r0 */
    frame[13] = (uint32_t)(uintptr_t)stop;            /* lr */
    frame[14] = (uint32_t)(uintptr_t)entry & ~1u;      /* pc */
    frame[15] = UINT32_C(1) << 24;                    /* xPSR Thumb bit */
    saved_stacks[task_count++] = frame;
    return true;
}

_Noreturn void coop_start(void)
{
    if (started || task_count == 0) {
        stop();
    }

    started = true;
    SCB->VTOR = (uint32_t)(uintptr_t)g_pfnVectors;
    NVIC_SetPriority(PendSV_IRQn, (1u << __NVIC_PRIO_BITS) - 1u);
    __DSB();
    __ISB();
    __asm volatile ("svc 0" ::: "memory");
    stop();
}

void coop_yield(void)
{
    if (!started || task_count < 2) {
        return;
    }

    SCB->ICSR = SCB_ICSR_PENDSVSET_Msk;
    __DSB();
    __ISB();
}

/* Both functions below are called in handler mode using the main stack. */
uint32_t *coop_first_stack(void)
{
    return saved_stacks[0];
}

uint32_t *coop_switch_stack(uint32_t *outgoing)
{
    saved_stacks[current_task] = outgoing;
    if (++current_task == task_count) {
        current_task = 0;
    }
    return saved_stacks[current_task];
}
