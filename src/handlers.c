#include "uart.h"

static void print_hex(unsigned int val);

// --- RESET HANDLER ---
void reset_handler(void) {
    uart_print("Reset Handler: Bootloader starting...\r\n");
    extern void main(void);
    main();
    while (1); // Main should not return
}

// --- UNDEFINED INSTRUCTION HANDLER ---
void undef_handler(void) {
    uart_print("Undefined Instruction Exception!\r\n");
    // Print LR, SP, and maybe PC if you expand assembly wrapper
    while (1);
}

// --- SUPERVISOR CALL HANDLER ---
void svc_handler(void) {
    uart_print("Supervisor Call (SVC) Exception!\r\n");
    while (1);
}

// --- PREFETCH ABORT HANDLER ---
void prefetch_abort_handler(void) {
    uart_print("Prefetch Abort Exception!\r\n");
    unsigned int ifsr;
    asm volatile ("mrc p15, 0, %0, c5, c0, 1" : "=r"(ifsr));
    uart_print("IFSR: 0x"); print_hex(ifsr); uart_print("\r\n");
    while (1);
}

// --- DATA ABORT HANDLER ---
void data_abort_handler(void) {
    uart_print("Data Abort Exception!\r\n");
    unsigned int dfsr, far;
    asm volatile ("mrc p15, 0, %0, c5, c0, 0" : "=r"(dfsr));
    asm volatile ("mrc p15, 0, %0, c6, c0, 0" : "=r"(far));
    uart_print("DFSR: 0x"); print_hex(dfsr); uart_print("\r\n");
    uart_print("FAR: 0x"); print_hex(far); uart_print("\r\n");
    while (1);
}

// --- RESERVED HANDLER ---
void reserved_handler(void) {
    uart_print("Reserved Exception!\r\n");
    while (1);
}

// --- IRQ HANDLER ---
void irq_handler(void) {
    uart_print("IRQ Exception!\r\n");
    // In a full system: read interrupt source from GIC, dispatch
    while (1);
}

// --- FIQ HANDLER ---
void fiq_handler(void) {
    uart_print("FIQ Exception!\r\n");
    while (1);
}

// --- HEX PRINT UTILITY ---
static void print_hex(unsigned int val) {
    for (int i = 7; i >= 0; i--) {
        unsigned char nibble = (val >> (i * 4)) & 0xF;
        char c = (nibble < 10) ? ('0' + nibble) : ('A' + nibble - 10);
        char str[2] = {c, 0};
        uart_print(str);
    }
}
