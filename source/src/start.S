/* QNX 6.5 process entry: same calling sequence as the factory programs (crt1), C only. */
.syntax unified
.arm
.text
.global _start
.type _start,%function
_start:
    mov r4, r0
    ldr r0, [sp]
    add r1, sp, #4
    add r2, r1, r0, lsl #2
    add r2, r2, #4
    mov r3, r2
1:  ldr ip, [r3], #4
    teq ip, #0
    bne 1b
    mov r5, r0
    mov r6, r1
    mov r7, r2
    sub sp, sp, #8          /* keep 8-byte alignment, exit function is the first stacked argument */
    bic sp, sp, #7
    str r4, [sp]
    bl _init_libc
    mov r0, r5
    mov r1, r6
    mov r2, r7
    bl aanav_main
    bl _exit
.size _start,.-_start
