#include <stdint.h>

#include "stm32h7xx.h"

#define TICK_HZ 1000u
#define LED_INTERVAL_TICKS 250u
#define GREEN_LED_PIN (UINT32_C(1) << 0)

extern const uint32_t g_pfnVectors[];

volatile uint32_t ticks;
volatile uint32_t led_transitions;
volatile uint32_t bringup_error;

/* The debugger uses this checkpoint to verify the interrupt count. */
__attribute__((noinline, noclone))
static void bringup_checkpoint(void)
{
    __asm volatile ("" ::: "memory");
}

void SysTick_Handler(void)
{
    ++ticks;
    if (ticks % LED_INTERVAL_TICKS == 0) {
        uint32_t off = GPIOB->ODR & GREEN_LED_PIN;
        GPIOB->BSRR = off ? GREEN_LED_PIN << 16 : GREEN_LED_PIN;
        ++led_transitions;
        bringup_checkpoint();
    }
}

int main(void)
{
    /* Use the current image's vectors whether it runs in flash or RAM. */
    SCB->VTOR = (uint32_t)(uintptr_t)g_pfnVectors;
    __DSB();
    __ISB();

    if ((CoreDebug->DHCSR & CoreDebug_DHCSR_C_DEBUGEN_Msk) != 0) {
        DBGMCU->CR |= DBGMCU_CR_DBG_SLEEPD1;
    }

    RCC->AHB4ENR |= RCC_AHB4ENR_GPIOBEN;
    (void)RCC->AHB4ENR;
    GPIOB->BSRR = GREEN_LED_PIN << 16;
    GPIOB->MODER = (GPIOB->MODER & ~UINT32_C(3)) | UINT32_C(1);

    SystemCoreClockUpdate();
    if (SysTick_Config(SystemCoreClock / TICK_HZ) != 0) {
        bringup_error = 1;
        bringup_checkpoint();
    }

    for (;;) {
        __WFI();
    }
}
