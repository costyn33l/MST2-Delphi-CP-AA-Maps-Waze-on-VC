/* ARM (not Thumb) replacements for the three division helpers in tetesh's probe.so. QNX 6.5 has no support for Thumb code: the unit's
 * AndroidAuto.core shows SIGILL inside __udivsi3. Placed over the old helpers, linked at their address. */
    .syntax unified
    .arm
    .text
    .global uidiv, uidivmod, uldivmod, over
uidiv:
uidivmod:                       @ r0 / r1 -> r0 quotient, r1 remainder
    cmp     r1, #0
    beq     3f
    clz     r3, r1
    clz     r2, r0
    subs    r3, r3, r2
    blt     2f
    mov     r2, #0
1:  cmp     r0, r1, lsl r3
    subcs   r0, r0, r1, lsl r3
    adc     r2, r2, r2
    subs    r3, r3, #1
    bge     1b
    mov     r1, r0
    mov     r0, r2
    bx      lr
2:  mov     r1, r0              @ smaller than the divisor
    mov     r0, #0
    bx      lr
3:  cmp     r0, #0              @ by zero: as libgcc, all ones unless 0 / 0
    mvnne   r0, #0
    bx      lr
uldivmod:                       @ r1:r0 / r3:r2 -> r1:r0 quotient, r3:r2 remainder
    orrs    ip, r2, r3
    beq     8f
    push    {r4-r8, lr}
    cmp     r1, #0
    clzne   r4, r1
    clzeq   r4, r0
    addeq   r4, r4, #32
    cmp     r3, #0
    clzne   r5, r3
    clzeq   r5, r2
    addeq   r5, r5, #32
    mov     r6, #0
    mov     r7, #0
    subs    r5, r5, r4
    blt     7f
    subs    r8, r5, #32         @ divisor up to the top bit of the number
    movpl   r3, r2, lsl r8
    movpl   r2, #0
    rsbmi   r8, r5, #32
    movmi   r3, r3, lsl r5
    orrmi   r3, r3, r2, lsr r8
    movmi   r2, r2, lsl r5
6:  adds    r6, r6, r6
    adc     r7, r7, r7
    subs    r4, r0, r2
    sbcs    ip, r1, r3
    movcs   r0, r4
    movcs   r1, ip
    orrcs   r6, r6, #1
    movs    r3, r3, lsr #1
    mov     r2, r2, rrx
    subs    r5, r5, #1
    bge     6b
7:  mov     r2, r0
    mov     r3, r1
    mov     r0, r6
    mov     r1, r7
    pop     {r4-r8, pc}
8:  orrs    ip, r0, r1
    mvnne   r0, #0
    mvnne   r1, #0
    bx      lr
over:
