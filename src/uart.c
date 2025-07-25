#include "uart.h"

// Replace with real UART base/registers
#define UART_BASE 0xDEADBEEF

void uart_init(void) {
    // Initialize UART (baud, parity, enable, etc.)
}

void uart_print(const char *str) {
    while (*str) {
        // Send character via UART
        // *(volatile unsigned int *)(UART_BASE) = *str;
        str++;
    }
}
