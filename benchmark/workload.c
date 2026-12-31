#include "stm32h7xx.h"

#include <stdbool.h>

#ifdef WORKLOAD_FREERTOS
#include "FreeRTOS.h"
#include "task.h"
#else
#include "rtos.h"
#endif

#ifndef WORKLOAD_TASKS
#define WORKLOAD_TASKS 4
#endif

_Static_assert(WORKLOAD_TASKS >= 2 && WORKLOAD_TASKS <= 63,
               "The workload supports 2–63 application tasks");
enum {
    APP_TASKS = WORKLOAD_TASKS,
    BACKGROUND_TASKS = APP_TASKS - 2,
    CHANNEL_SLOTS = BACKGROUND_TASKS > 0 ? BACKGROUND_TASKS : 1,
    STACK_WORDS = 128,
    WORKLOAD_SAMPLES = 256,
};

#ifdef WORKLOAD_FREERTOS
typedef StackType_t task_stack_word_t;
static StaticTask_t controls[APP_TASKS];
#else
typedef uint32_t task_stack_word_t;
#endif

static _Alignas(8) task_stack_word_t stacks[APP_TASKS][STACK_WORDS];

struct workload_results {
    uint32_t total_background_jobs;
    uint32_t checksum;
    uint32_t handoff_cycles[WORKLOAD_SAMPLES];
    uint32_t background_during_handoff[WORKLOAD_SAMPLES];
};

struct workload_results workload_results;
volatile uint32_t workload_error;
volatile uint32_t workload_complete;
volatile uint32_t samples_captured;
static uint32_t channels[CHANNEL_SLOTS];
static volatile uint32_t background_jobs[CHANNEL_SLOTS];
static volatile uint32_t background_checksum[CHANNEL_SLOTS];

static volatile bool handoff_pending;
static uint32_t handoff_start;
static uint32_t jobs_at_start;

__attribute__((noinline, noclone))
static _Noreturn void workload_checkpoint(void)
{
    for (;;) {
        __NOP();
    }
}

static _Noreturn void fail(uint32_t error)
{
    workload_error = error;
    workload_checkpoint();
}

static uint32_t cycles_now(void)
{
    __DSB();
    __ISB();
    return DWT->CYCCNT;
}

static void task_delay(uint32_t ticks)
{
#ifdef WORKLOAD_FREERTOS
    vTaskDelay(ticks);
#else
    if (!rtos_sleep(ticks)) {
        fail(1);
    }
#endif
}

static uint32_t count_background_jobs(void)
{
    uint32_t total = 0;
#if WORKLOAD_TASKS > 2
    for (unsigned channel = 0; channel < BACKGROUND_TASKS; ++channel) {
        total += background_jobs[channel];
    }
#endif
    return total;
}

/* Model a periodic filter using a reproducible integer input stream. */
static void background(void *argument)
{
    unsigned channel = *(const unsigned *)argument;
    uint32_t input = 123u + channel;
    uint32_t filtered = 0;
    uint32_t period = 7u + (6u * channel) % 11u;
    for (;;) {
        for (unsigned sample = 0; sample < 64; ++sample) {
            input = input * 1664525u + 1013904223u;
            filtered = (7u * filtered + (input >> 16)) >> 3;
        }
        background_checksum[channel] = filtered;
        ++background_jobs[channel];
        task_delay(period);
    }
}

static void producer(void *argument)
{
    (void)argument;
    task_delay(19); /* Let the workers and the observer start. */

    for (unsigned sample = 0; sample < WORKLOAD_SAMPLES; ++sample) {
        if (handoff_pending) {
            fail(2);
        }
        jobs_at_start = count_background_jobs();
        handoff_start = cycles_now();
        handoff_pending = true;
        task_delay(19);
    }

    if (samples_captured != WORKLOAD_SAMPLES) {
        fail(3);
    }

#if WORKLOAD_TASKS > 2
    for (unsigned channel = 0; channel < BACKGROUND_TASKS; ++channel) {
        if (background_jobs[channel] == 0) {
            fail(3);
        }
        workload_results.checksum = workload_results.checksum * 33u +
                                    background_checksum[channel];
    }
#endif
    workload_results.total_background_jobs = count_background_jobs();
    workload_complete = 1;
    workload_checkpoint();
}

static void observer(void *argument)
{
    (void)argument;
    for (;;) {
        if (handoff_pending) {
            uint32_t end = cycles_now();
            unsigned index = samples_captured;
            if (index >= WORKLOAD_SAMPLES) {
                fail(4);
            }
            workload_results.handoff_cycles[index] = end - handoff_start;
            workload_results.background_during_handoff[index] =
                count_background_jobs() - jobs_at_start;
            ++samples_captured;
            handoff_pending = false;
        }
    }
}

#ifdef WORKLOAD_FREERTOS
void vApplicationGetIdleTaskMemory(StaticTask_t **control, StackType_t **stack,
                                  uint32_t *words)
{
    static StaticTask_t idle_control;
    static _Alignas(8) StackType_t idle_stack[configMINIMAL_STACK_SIZE];
    *control = &idle_control;
    *stack = idle_stack;
    *words = configMINIMAL_STACK_SIZE;
}
#endif

static unsigned task_priority(unsigned task)
{
#if WORKLOAD_TASKS > 31
    /* Leave the endpoints at unique priorities. Spread workers over the
     * other 29 application levels in both kernels. */
    if (task == 0) {
        return 1;
    }
    if (task == APP_TASKS - 1) {
        return 31;
    }
    return 2u + (task - 1u) * 29u / BACKGROUND_TASKS;
#else
    return task + 1u;
#endif
}

int main(void)
{
    SystemCoreClockUpdate();
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    *(volatile uint32_t *)(DWT_BASE + 0xfb0u) = UINT32_C(0xc5acce55);
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    uint32_t start = cycles_now();
    if (cycles_now() == start) {
        fail(5);
    }

    for (unsigned task = 0; task < APP_TASKS; ++task) {
        void (*entry)(void *) = observer;
        void *argument = NULL;
        if (task == APP_TASKS - 1) {
            entry = producer;
        } else if (task != 0) {
            unsigned channel = APP_TASKS - 2u - task;
            channels[channel] = channel;
            argument = &channels[channel];
            entry = background;
        }
#ifdef WORKLOAD_FREERTOS
        if (xTaskCreateStatic(entry, "bench", STACK_WORDS, argument,
                              task_priority(task), stacks[task], &controls[task]) == NULL) {
            fail(6);
        }
#else
        if (!rtos_add_task(entry, argument, stacks[task],
                           STACK_WORDS, task_priority(task))) {
            fail(6);
        }
#endif
    }

#ifdef WORKLOAD_FREERTOS
    extern const uint32_t g_pfnVectors[];
    SCB->VTOR = (uint32_t)(uintptr_t)g_pfnVectors;
    __DSB();
    __ISB();
    vTaskStartScheduler();
    fail(7);
#else
    rtos_start(RTOS_PREEMPTIVE);
#endif
}
