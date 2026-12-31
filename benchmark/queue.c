#include "scheduler.h"
#include "stm32h7xx.h"

#include "FreeRTOS.h"
#include "list.h"

#define MAX_SLEEPERS 31u
#define SAMPLES 32u
#define PREPARED_CASES 8u
#define POSITIONS 3u

typedef struct {
    uint32_t sleepers;
    uint32_t position;
    uint32_t list_cycles[SAMPLES];
    uint32_t wheel_cycles[SAMPLES];
} result_t;

static struct sleep_wheel wheel;
static struct task wheel_nodes[MAX_SLEEPERS + 1];
static List_t sorted;
static ListItem_t list_nodes[MAX_SLEEPERS + 1];

result_t results[PREPARED_CASES][POSITIONS];
volatile uint32_t benchmark_error;
volatile uint32_t benchmark_complete;

static uint32_t ticks_now(void)
{
    __DSB();
    __ISB();
    return DWT->CYCCNT;
}

static uint32_t measure_list(unsigned sleepers)
{
    uint32_t start = ticks_now();
    vListInsert(&sorted, &list_nodes[sleepers]);
    return ticks_now() - start;
}

static uint32_t measure_wheel(unsigned sleepers, uint32_t wake_tick)
{
    uint32_t start = ticks_now();
    sleep_queue_insert(&wheel, &wheel_nodes[sleepers], wake_tick);
    return ticks_now() - start;
}

static void setup(unsigned sleepers, uint32_t wake_tick)
{
    vListInitialise(&sorted);
    for (unsigned index = 0; index < SLEEP_WHEEL_SLOTS; ++index) {
        wheel.buckets[index] = 0;
    }

    for (unsigned index = 0; index < sleepers; ++index) {
        uint32_t tick = 102u + 2u * index;
        vListInitialiseItem(&list_nodes[index]);
        listSET_LIST_ITEM_VALUE(&list_nodes[index], tick);
        vListInsert(&sorted, &list_nodes[index]);
        wheel_nodes[index].bit = UINT32_C(1) << index;
        sleep_queue_insert(&wheel, &wheel_nodes[index], tick);
    }

    wheel_nodes[sleepers].bit = UINT32_C(1) << sleepers;
    vListInitialiseItem(&list_nodes[sleepers]);
    listSET_LIST_ITEM_VALUE(&list_nodes[sleepers], wake_tick);
}

static bool inserted_correctly(unsigned sleepers, uint32_t wake_tick,
                               unsigned position)
{
    const ListItem_t *item = listGET_HEAD_ENTRY(&sorted);
    for (unsigned index = 0; index < position; ++index) {
        item = listGET_NEXT(item);
    }
    uint32_t bucket = wheel.buckets[wake_tick & (SLEEP_WHEEL_SLOTS - 1u)];
    return item == &list_nodes[sleepers] &&
           listCURRENT_LIST_LENGTH(&sorted) == sleepers + 1u &&
           bucket == wheel_nodes[sleepers].bit;
}

/* Debugger breakpoint and stable stopping point for result collection. */
__attribute__((noinline, noclone))
static _Noreturn void benchmark_done(void)
{
    for (;;) {
        __WFI();
    }
}

int main(void)
{
    static const unsigned counts[PREPARED_CASES] = {0, 1, 2, 3, 4, 8, 16, 31};
    __disable_irq();
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    /* Unlock the Cortex-M7 DWT before enabling its cycle counter. */
    *(volatile uint32_t *)(DWT_BASE + 0xfb0u) = UINT32_C(0xc5acce55);
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    uint32_t start = ticks_now();
    if (ticks_now() == start) {
        benchmark_error = 1;
        benchmark_done();
    }

    for (unsigned test = 0; test < PREPARED_CASES; ++test) {
        unsigned sleepers = counts[test];
        const unsigned positions[POSITIONS] = {0, sleepers / 2u, sleepers};
        for (unsigned row = 0; row < POSITIONS; ++row) {
            result_t *result = &results[test][row];
            unsigned position = positions[row];
            uint32_t wake_tick = 101u + 2u * position;
            result->sleepers = sleepers;
            result->position = position;

            for (unsigned sample = 0; sample < SAMPLES; ++sample) {
                setup(sleepers, wake_tick);
                if (sample % 2u == 0) {
                    result->list_cycles[sample] = measure_list(sleepers);
                    result->wheel_cycles[sample] = measure_wheel(sleepers, wake_tick);
                } else {
                    result->wheel_cycles[sample] = measure_wheel(sleepers, wake_tick);
                    result->list_cycles[sample] = measure_list(sleepers);
                }

                if (!inserted_correctly(sleepers, wake_tick, position)) {
                    benchmark_error = 2;
                    benchmark_done();
                }
            }
        }
    }

    benchmark_complete = 1;
    benchmark_done();
}
