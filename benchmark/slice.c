#include "stm32h7xx.h"

#include <stdbool.h>

#ifdef WORKLOAD_FREERTOS
#include "FreeRTOS.h"
#include "task.h"
#else
#include "rtos.h"
#endif

enum { TEST_TICKS = 240, STACK_WORDS = 128, TASKS = 3 };

#ifdef WORKLOAD_FREERTOS
typedef StackType_t stack_word_t;
static StaticTask_t controls[TASKS];
#else
typedef uint32_t stack_word_t;
#endif

static _Alignas(8) stack_word_t stacks[TASKS][STACK_WORDS];
static const unsigned worker_ids[2] = {0, 1};
volatile uint32_t slice_iterations[2];
volatile uint32_t slice_turns[2];
volatile uint32_t slice_elapsed;
volatile uint32_t slice_error;

__attribute__((noinline, noclone))
static _Noreturn void slice_checkpoint(void)
{
    for (;;) {
        __NOP();
    }
}

static _Noreturn void fail(uint32_t error)
{
    slice_error = error;
    slice_checkpoint();
}

static void worker(void *argument)
{
    unsigned id = *(const unsigned *)argument;
    uint32_t last_peer_count = 0;
    for (;;) {
        ++slice_iterations[id];
        uint32_t peer_count = slice_iterations[id ^ 1u];
        if (peer_count != last_peer_count) {
            last_peer_count = peer_count;
            ++slice_turns[id];
        }
    }
}

static void monitor(void *argument)
{
    (void)argument;
    uint32_t start = DWT->CYCCNT;
#ifdef WORKLOAD_FREERTOS
    vTaskDelay(TEST_TICKS);
#else
    if (!rtos_sleep(TEST_TICKS)) {
        fail(1);
    }
#endif
    slice_elapsed = DWT->CYCCNT - start;

    if (slice_elapsed == 0) {
        fail(2);
    }
#if RTOS_TIME_SLICING
    if (slice_turns[0] < TEST_TICKS / 2u - 4u ||
        slice_turns[1] < TEST_TICKS / 2u - 4u) {
        fail(3);
    }
#else
    if ((slice_iterations[0] == 0) == (slice_iterations[1] == 0)) {
        fail(4);
    }
#endif
    slice_checkpoint();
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

int main(void)
{
    SystemCoreClockUpdate();
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    *(volatile uint32_t *)(DWT_BASE + 0xfb0u) = UINT32_C(0xc5acce55);
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

    for (unsigned task = 0; task < TASKS; ++task) {
        bool is_monitor = task == 2;
        void (*entry)(void *) = is_monitor ? monitor : worker;
        void *argument = is_monitor ? NULL : (void *)&worker_ids[task];
        unsigned priority = is_monitor ? 2 : 1;
#ifdef WORKLOAD_FREERTOS
        if (xTaskCreateStatic(entry, "slice", STACK_WORDS, argument, priority,
                              stacks[task], &controls[task]) == NULL) {
#else
        if (!rtos_add_task(entry, argument, stacks[task], STACK_WORDS, priority)) {
#endif
            fail(5);
        }
    }

#ifdef WORKLOAD_FREERTOS
    extern const uint32_t g_pfnVectors[];
    SCB->VTOR = (uint32_t)(uintptr_t)g_pfnVectors;
    __DSB();
    __ISB();
    vTaskStartScheduler();
    fail(6);
#else
    rtos_start(RTOS_PREEMPTIVE);
#endif
}
