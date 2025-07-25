ENTRY(_start)
SECTIONS
{
    . = 0x80000;

    .text : {
        *(.text*)
    }

    .rodata : {
        *(.rodata*)
    }

    .data : {
        *(.data*)
    }

    .bss : {
        *(.bss*)
        *(COMMON)
    }

    _stack_top = . + 0x1000; /* 4KB stack */
}
