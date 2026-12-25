.section .text.boot,"ax"
.global _start
.type _start, %function
_start:
    mrs x0, mpidr_el1
    and x0, x0, #0xff
    cbz x0, .Lprimary
.Lsecondary_park:
    wfe
    b .Lsecondary_park

.Lprimary:
    ldr x0, =_stack_top
    mov sp, x0

    ldr x0, =__bss_start
    ldr x1, =__bss_end
    cmp x0, x1
    b.hs .Lbss_done
.Lbss_clear:
    str xzr, [x0], #8
    cmp x0, x1
    b.lo .Lbss_clear
.Lbss_done:
    bl flightos_kernel_main

.Lreturned:
    wfe
    b .Lreturned
.size _start, .-_start

.section .note.GNU-stack,"",%progbits
