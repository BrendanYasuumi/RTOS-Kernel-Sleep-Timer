#ifndef BENCHMARK_FREERTOS_CONFIG_H
#define BENCHMARK_FREERTOS_CONFIG_H

/* Shared by the primitive benchmark and the native FreeRTOS workload. */
#define configUSE_PREEMPTION 1
#define configUSE_16_BIT_TICKS 0
#define configMAX_PRIORITIES 32
#define configMINIMAL_STACK_SIZE 128
#define configUSE_IDLE_HOOK 0
#define configUSE_TICK_HOOK 0
#define configMAX_SYSCALL_INTERRUPT_PRIORITY 0x50

#ifdef WORKLOAD_FREERTOS
#include "stm32h7xx.h"
#define configCPU_CLOCK_HZ SystemCoreClock
#define configTICK_RATE_HZ 1000
#define configUSE_PORT_OPTIMISED_TASK_SELECTION 1
#ifndef RTOS_TIME_SLICING
#define RTOS_TIME_SLICING 0
#endif
#define configUSE_TIME_SLICING RTOS_TIME_SLICING
#define configSUPPORT_STATIC_ALLOCATION 1
#define configSUPPORT_DYNAMIC_ALLOCATION 0
#define configKERNEL_INTERRUPT_PRIORITY 0xf0
#define INCLUDE_vTaskDelay 1
#define vPortSVCHandler SVC_Handler
#define xPortPendSVHandler PendSV_Handler
#define xPortSysTickHandler SysTick_Handler
#endif

#endif
