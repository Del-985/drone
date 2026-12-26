.section .text.boot,"ax"
.global _start
.type _start, %function
_start:
    msr daifset, #0xf             // mask asynchronous exceptions before setup
    mrs x0, mpidr_el1
    and x0, x0, #0xff
    cbz x0, .Lprimary
.Lsecondary_park:
    wfe
    b .Lsecondary_park

.Lprimary:
    mrs x0, CurrentEL
    lsr x0, x0, #2
    cmp x0, #1
    b.eq .Lel1
    cmp x0, #2
    b.ne .Lsecondary_park           // EL3 entry is not supported

    // Drop from EL2 to EL1h with interrupts masked.
    mov x0, #(1 << 31)              // HCR_EL2.RW: EL1 is AArch64
    msr hcr_el2, x0
    mrs x0, cnthctl_el2
    orr x0, x0, #3                  // let EL1 use the physical counter and timer
    msr cnthctl_el2, x0
    msr cntvoff_el2, xzr
    ldr x0, =0x30d00800             // SCTLR_EL1 RES1 bits; MMU and caches off
    msr sctlr_el1, x0
    mov x0, #0x3c5                  // EL1h, DAIF masked
    msr spsr_el2, x0
    adr x0, .Lel1
    msr elr_el2, x0
    eret

.Lel1:
    msr daifset, #0xf
    msr spsel, #1                 // EL1h: use SP_EL1 even on direct EL1 entry
    isb
    // Trap unaligned accesses, as Device memory does with the MMU off, so that
    // emulators catch them too.
    mrs x0, sctlr_el1
    orr x0, x0, #2                  // SCTLR_EL1.A
    msr sctlr_el1, x0
    isb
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
