// vectors.c - Vector table support for STM32MP1 (Cortex-A7)

void vectors_init(void) {
    // For STM32MP1, this is usually not required unless you want to relocate the vector table.
    // Example for relocating (if needed):
    // extern void _vector_table(void);
    // asm volatile ("mcr p15, 0, %0, c12, c0, 0" : : "r"(&_vector_table));
}
