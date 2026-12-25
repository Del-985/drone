/* QEMU virt AArch64 EL1 exception vectors for experimental FlightOS 0.5.0-dev. */
.section .text,"ax"

.macro vector_stub target
    .balign 128
    b \target
.endm

.balign 2048
.global flightos_vector_table
.type flightos_vector_table, %object
flightos_vector_table:
    /* Current EL with SP0 */
    vector_stub .Lvec_sync
    vector_stub .Lvec_irq
    vector_stub .Lvec_fiq
    vector_stub .Lvec_serror
    /* Current EL with SPx */
    vector_stub .Lvec_sync
    vector_stub .Lvec_irq
    vector_stub .Lvec_fiq
    vector_stub .Lvec_serror
    /* Lower EL using AArch64 */
    vector_stub .Lvec_other
    vector_stub .Lvec_other
    vector_stub .Lvec_other
    vector_stub .Lvec_other
    /* Lower EL using AArch32 */
    vector_stub .Lvec_other
    vector_stub .Lvec_other
    vector_stub .Lvec_other
    vector_stub .Lvec_other
.size flightos_vector_table, .-flightos_vector_table

.Lvec_irq:
    sub sp, sp, #160
    stp x0, x1, [sp, #0]
    stp x2, x3, [sp, #16]
    stp x4, x5, [sp, #32]
    stp x6, x7, [sp, #48]
    stp x8, x9, [sp, #64]
    stp x10, x11, [sp, #80]
    stp x12, x13, [sp, #96]
    stp x14, x15, [sp, #112]
    stp x16, x17, [sp, #128]
    stp x29, x30, [sp, #144]
    bl flightos_irq_dispatch
    ldp x29, x30, [sp, #144]
    ldp x16, x17, [sp, #128]
    ldp x14, x15, [sp, #112]
    ldp x12, x13, [sp, #96]
    ldp x10, x11, [sp, #80]
    ldp x8, x9, [sp, #64]
    ldp x6, x7, [sp, #48]
    ldp x4, x5, [sp, #32]
    ldp x2, x3, [sp, #16]
    ldp x0, x1, [sp, #0]
    add sp, sp, #160
    eret

.Lvec_sync:
    mov x0, #0
    b .Lvec_trap

.Lvec_fiq:
    mov x0, #1
    b .Lvec_trap

.Lvec_serror:
    mov x0, #2
    b .Lvec_trap

.Lvec_other:
    mov x0, #3

.Lvec_trap:
    mrs x1, esr_el1
    mrs x2, elr_el1
    mrs x3, far_el1
    bl flightos_exception_handler
.Lvec_park:
    wfe
    b .Lvec_park

.global flightos_install_vectors
.type flightos_install_vectors, %function
flightos_install_vectors:
    ldr x0, =flightos_vector_table
    msr vbar_el1, x0
    isb
    ret
.size flightos_install_vectors, .-flightos_install_vectors

.global flightos_enable_irq
.type flightos_enable_irq, %function
flightos_enable_irq:
    msr daifclr, #2
    isb
    ret
.size flightos_enable_irq, .-flightos_enable_irq

.global flightos_disable_irq
.type flightos_disable_irq, %function
flightos_disable_irq:
    msr daifset, #2
    isb
    ret
.size flightos_disable_irq, .-flightos_disable_irq

.section .note.GNU-stack,"",%progbits
