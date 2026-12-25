/* QEMU virt AArch64 testing only; this layout is not for NXP S32G-VNP-RDB3. */
ENTRY(_start)

PHDRS
{
    text PT_LOAD FLAGS(5);
    rodata PT_LOAD FLAGS(4);
    data PT_LOAD FLAGS(6);
}

SECTIONS
{
    . = 0x40000000;
    _kernel_start = .;

    .text : ALIGN(16)
    {
        KEEP(*(.text.boot))
        *(.text*)
    } :text

    .rodata : ALIGN(16)
    {
        *(.rodata*)
    } :rodata

    .data : ALIGN(16)
    {
        *(.data*)
    } :data

    .bss (NOLOAD) : ALIGN(16)
    {
        . = ALIGN(16);
        __bss_start = .;
        *(.bss*)
        *(COMMON)
        . = ALIGN(16);
        __bss_end = .;
    } :data

    _kernel_end = .;

    .stack (NOLOAD) : ALIGN(16)
    {
        . = ALIGN(16);
        _stack_bottom = .;
        . += 64K;
        _stack_top = .;
    } :data

    /* Static kernel arena for QEMU virt only; not an S32G-VNP-RDB3 memory map. */
    .heap (NOLOAD) : ALIGN(16)
    {
        . = ALIGN(16);
        _heap_start = .;
        . += 64K;
        _heap_end = .;
    } :data

    /DISCARD/ :
    {
        *(.eh_frame*)
        *(.comment)
        *(.note*)
    }
}
