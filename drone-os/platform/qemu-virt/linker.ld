/* QEMU virt AArch64 testing only; this layout is not for NXP S32G-VNP-RDB3. */
ENTRY(_start)

SECTIONS
{
    . = 0x40000000;
    _kernel_start = .;

    .text : ALIGN(16)
    {
        KEEP(*(.text.boot))
        *(.text*)
    }

    .rodata : ALIGN(16)
    {
        *(.rodata*)
    }

    .data : ALIGN(16)
    {
        *(.data*)
    }

    .bss (NOLOAD) : ALIGN(16)
    {
        . = ALIGN(16);
        __bss_start = .;
        *(.bss*)
        *(COMMON)
        . = ALIGN(16);
        __bss_end = .;
    }

    _kernel_end = .;

    .stack (NOLOAD) : ALIGN(16)
    {
        . = ALIGN(16);
        _stack_bottom = .;
        . += 64K;
        _stack_top = .;
    }

    /* Static kernel arena for QEMU virt only; not an S32G-VNP-RDB3 memory map. */
    .heap (NOLOAD) : ALIGN(16)
    {
        . = ALIGN(16);
        _heap_start = .;
        . += 64K;
        _heap_end = .;
    }

    /DISCARD/ :
    {
        *(.eh_frame*)
        *(.comment)
        *(.note*)
    }
}
