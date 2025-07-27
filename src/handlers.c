#include "uart.h"

// Forward declarations of utility
static void print_hex(unsigned int val);

// --- RESET HANDLER ---
void reset_handler(void) {
    uart_print("Reset Handler: Bootloader starting...\r\n");
    // Call system init functions here if needed
    // e.g., clock_init(); memory_init(); peripherals_init();
    // Jump to main (if not already done in startup)
    extern void main(void);
    main();
    while (1); // If main returns, hang
}

// --- UNDEFINED INSTRUCTION HANDLER ---
void undef_handler(void) {
    uart_print("Undefined Instruction Exception!\r\n");
    // Could print fault address or other debug info here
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
    while (1);
}

// --- DATA ABORT HANDLER ---
void data_abort_handler(void) {
    uart_print("Data Abort Exception!\r\n");
    // Optionally dump the fault address:
    unsigned int fault_addr;
    asm volatile ("mrc p15, 0, %0, c6, c0, 0" : "=r"(fault_addr));
    uart_print("Fault address: 0x");
    print_hex(fault_addr);
    uart_print("\r\n");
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
    // In a real bootloader, read GIC and dispatch to IRQ source handler here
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
        uart_print((char[2]){c, 0});
    }
}
