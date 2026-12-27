/* QEMU virt AArch64 EL1 exception vectors for experimental FlightOS. */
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
    sub sp, sp, #176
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
    str x18, [sp, #160]
    // Emulator-only: deliberately exercise the target ABI's caller-saved x18
    // so the boot regression detects an omitted save even if the C++ handler
    // happens not to allocate x18 in a particular compiler/optimization.
#if FLIGHTOS_DIAGNOSTICS
    mov x18, xzr
#endif
    bl flightos_irq_dispatch
    ldr x18, [sp, #160]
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
    add sp, sp, #176
    eret

.Lvec_sync:
    stp x0, x1, [sp, #-16]!
    mrs x0, esr_el1
    ldr x1, =0xf2005e1f             // the self-test's brk
    cmp x0, x1
    b.ne 1f
    mrs x0, elr_el1
    adr x1, .Lselftest_brk
    cmp x0, x1
    b.ne 1f
    add x0, x0, #4
    msr elr_el1, x0
    ldp x0, x1, [sp], #16
    mov x0, #1
    eret
1:  ldp x0, x1, [sp], #16
    mov x0, #0
    b .Lvec_trap

// Returns 1 only if a synchronous exception reached the handler and returned.
.global flightos_exception_selftest
.type flightos_exception_selftest, %function
flightos_exception_selftest:
    mov x0, #0
.Lselftest_brk:
    brk #0x5e1f
    ret
.size flightos_exception_selftest, .-flightos_exception_selftest

// x0 = aligned timer count address, x1 = counter deadline delta,
// x2 = independent iteration bound. Returns 1 on IRQ and x18 preservation,
// 2 for x18 mismatch, 0 on timeout. IRQ is masked on entry and return.
.global flightos_irq_register_selftest
.type flightos_irq_register_selftest, %function
flightos_irq_register_selftest:
    stp x18, xzr, [sp, #-16]!
    mov x5, #0x5e1f
    mov x18, x5
    isb
    mrs x3, cntpct_el0
    msr daifclr, #2
    isb
.Lirq_wait:
    ldr x4, [x0]
    cmp x4, #3
    b.hs .Lirq_seen
    cbz x2, .Lirq_timeout
    sub x2, x2, #1
    isb
    mrs x4, cntpct_el0
    sub x4, x4, x3
    cmp x4, x1
    b.lo .Lirq_wait
.Lirq_timeout:
    mov x0, #0
    b .Lirq_test_done
.Lirq_seen:
    mov x0, #1
.Lirq_test_done:
    msr daifset, #2
    isb
    cmp x18, x5
    b.eq .Lirq_restore
    mov x0, #2
.Lirq_restore:
    ldp x18, xzr, [sp], #16
    ret
.size flightos_irq_register_selftest, .-flightos_irq_register_selftest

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
