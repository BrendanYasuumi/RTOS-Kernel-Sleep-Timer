.syntax unified
.thumb

/* Use different values per register and per task. Restore the caller's own
   callee-saved registers before returning the check result in r0. */
.macro load_pattern reg
    mov \reg, r0
    adds r0, #1
.endm

.macro check_pattern reg
    cmp \reg, r1
    bne 1f
    adds r1, #1
.endm

.global yield_preserves_registers
.type yield_preserves_registers, %function
.thumb_func
yield_preserves_registers:
    push {r0-r2, r4-r11, lr}
    load_pattern r4
    load_pattern r5
    load_pattern r6
    load_pattern r7
    load_pattern r8
    load_pattern r9
    load_pattern r10
    load_pattern r11
    bl coop_yield
    ldr r1, [sp]
    check_pattern r4
    check_pattern r5
    check_pattern r6
    check_pattern r7
    check_pattern r8
    check_pattern r9
    check_pattern r10
    check_pattern r11
    movs r0, #1
    b 2f
1:
    movs r0, #0
2:
    pop {r1-r3, r4-r11, pc}
.size yield_preserves_registers, .-yield_preserves_registers
