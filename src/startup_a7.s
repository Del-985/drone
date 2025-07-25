    .section .vectors, "ax"
    .align 7
    .global _vector_table

// ARMv7-A Exception Vector Table for STM32MP1
_vector_table:
    ldr pc, =reset_handler              // 0x00 Reset
    ldr pc, =undef_handler              // 0x04 Undefined Instruction
    ldr pc, =svc_handler                // 0x08 Supervisor Call (SVC)
    ldr pc, =prefetch_abort_handler     // 0x0C Prefetch Abort
    ldr pc, =data_abort_handler         // 0x10 Data Abort
    ldr pc, =reserved_handler           // 0x14 Reserved
    ldr pc, =irq_handler                // 0x18 IRQ
    ldr pc, =fiq_handler                // 0x1C FIQ

    .section .text
    .global _start

// Standard startup routine
_start:
    ldr sp, =_stack_top

    /* Zero .bss */
    ldr r0, =__bss_start__
    ldr r1, =__bss_end__
    mov r2, #0
bss_loop:
    cmp r0, r1
    bge bss_done
    str r2, [r0], #4
    b bss_loop
bss_done:

    bl vectors_init    /* Optional: set up VBAR (vector base address register) */
    bl idt_init        /* Optional: init interrupt controller/GIC */
    bl main

hang:
    b hang

    .extern vectors_init
    .extern idt_init
    .extern main
    .extern _stack_top

    /* Symbols for linker */
    .extern __bss_start__
    .extern __bss_end__
