    .section .text
    .global _start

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

    bl vectors_init    /* Set up vector table */
    bl idt_init        /* Optional: additional handler setup */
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
