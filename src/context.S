.syntax unified
.thumb

.global SVC_Handler
.type SVC_Handler, %function
.thumb_func
SVC_Handler:
    bl rtos_first_stack
    ldmia r0!, {r4-r11}
    msr psp, r0
    isb
    ldr lr, =0xfffffffd         /* Exception return to thread mode on PSP. */
    bx lr
.size SVC_Handler, .-SVC_Handler

.global PendSV_Handler
.type PendSV_Handler, %function
.thumb_func
PendSV_Handler:
    cpsid i                     /* Keep SysTick out of the scheduler update. */
    mrs r0, psp
    stmdb r0!, {r4-r11}
    push {r3, lr}               /* Save EXC_RETURN and keep MSP aligned. */
    bl rtos_switch_stack
    pop {r3, lr}
    ldmia r0!, {r4-r11}
    msr psp, r0
    isb
    cpsie i
    bx lr
.size PendSV_Handler, .-PendSV_Handler
