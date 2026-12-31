#include "rtos.h"
#include "scheduler.h"

#include "stm32h7xx.h"

enum { MAX_TASKS = 4, FRAME_WORDS = 16, MIN_STACK_WORDS = 64, TICK_HZ = 1000 };

extern const uint32_t g_pfnVectors[];
static struct task tasks[MAX_TASKS + 1];
static _Alignas(8) uint32_t idle_stack[MIN_STACK_WORDS];
static size_t task_count;
static size_t current_task;
static bool started;
static enum rtos_mode scheduling_mode;

static _Noreturn void stop(void)
{
    __disable_irq();
    for (;;) {
        __WFI();
    }
}

static void idle(void *argument)
{
    (void)argument;
    for (;;) {
        __WFI();
    }
}

static void add_task(rtos_entry_t entry, void *argument, uint32_t *stack,
                     size_t words, unsigned priority)
{
    /* Build the stack layout that PendSV and exception return restore. */
    uint32_t *frame = stack + (words & ~(size_t)1) - FRAME_WORDS;
    for (unsigned index = 0; index < FRAME_WORDS; ++index) {
        frame[index] = 0;
    }
    frame[8] = (uint32_t)(uintptr_t)argument;         /* r0 */
    frame[13] = (uint32_t)(uintptr_t)stop;            /* lr */
    frame[14] = (uint32_t)(uintptr_t)entry & ~1u;      /* pc */
    frame[15] = UINT32_C(1) << 24;                    /* xPSR Thumb bit */
    tasks[task_count++] = (struct task){.stack = frame, .priority = priority};
}

bool rtos_add_task(rtos_entry_t entry, void *argument, uint32_t *stack,
                   size_t words, unsigned priority)
{
    if (started || task_count == MAX_TASKS || entry == NULL || stack == NULL ||
        ((uintptr_t)stack & 7u) != 0 || words < MIN_STACK_WORDS || priority == 0) {
        return false;
    }
    add_task(entry, argument, stack, words, priority);
    return true;
}

_Noreturn void rtos_start(enum rtos_mode mode)
{
    if (started || task_count == 0 ||
        (mode != RTOS_COOPERATIVE && mode != RTOS_PREEMPTIVE)) {
        stop();
    }

    scheduling_mode = mode;
    SCB->VTOR = (uint32_t)(uintptr_t)g_pfnVectors;
    NVIC_SetPriority(PendSV_IRQn, (1u << __NVIC_PRIO_BITS) - 1u);
    if (mode == RTOS_PREEMPTIVE) {
        add_task(idle, NULL, idle_stack, MIN_STACK_WORDS, 0);
        current_task = scheduler_pick(tasks, task_count, task_count - 1u);

        SystemCoreClockUpdate();
        uint32_t cycles = SystemCoreClock / TICK_HZ;
        if (cycles == 0 || cycles - 1u > SysTick_LOAD_RELOAD_Msk) {
            stop();
        }
        SysTick->LOAD = cycles - 1u;
        SysTick->VAL = 0;
        NVIC_SetPriority(SysTick_IRQn, (1u << __NVIC_PRIO_BITS) - 2u);
    }
    started = true;
    __DSB();
    __ISB();
    __asm volatile ("svc 0" ::: "memory");
    stop();
}

static void request_switch(void)
{
    SCB->ICSR = SCB_ICSR_PENDSVSET_Msk;
    __DSB();
    __ISB();
}

void rtos_yield(void)
{
    if (started && task_count > 1) {
        request_switch();
    }
}

bool rtos_wait_for_tick(void)
{
    if (!started || scheduling_mode != RTOS_PREEMPTIVE || __get_IPSR() != 0 ||
        __get_PRIMASK() != 0 || __get_BASEPRI() != 0 || __get_FAULTMASK() != 0) {
        return false;
    }

    __disable_irq();
    tasks[current_task].waiting_for_tick = true;
    request_switch();
    __enable_irq();
    __ISB();
    return true;
}

void SysTick_Handler(void)
{
    scheduler_tick(tasks, task_count);
    size_t next = scheduler_pick(tasks, task_count, current_task);
    if (tasks[next].priority > tasks[current_task].priority) {
        request_switch();
    }
}

/* These routines run in handler mode on the main stack. */
uint32_t *rtos_first_stack(void)
{
    if (scheduling_mode == RTOS_PREEMPTIVE) {
        /* SVC is active, so the lower-priority tick waits for exception return. */
        SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk | SysTick_CTRL_TICKINT_Msk |
                        SysTick_CTRL_ENABLE_Msk;
    }
    return tasks[current_task].stack;
}

uint32_t *rtos_switch_stack(uint32_t *outgoing)
{
    tasks[current_task].stack = outgoing;
    if (scheduling_mode == RTOS_PREEMPTIVE) {
        current_task = scheduler_pick(tasks, task_count, current_task);
    } else if (++current_task == task_count) {
        current_task = 0;
    }
    return tasks[current_task].stack;
}
