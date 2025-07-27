// handlers.c - Exception and interrupt handlers for STM32MP1 (Cortex-A7)
#include "uart.h"

void reset_handler(void)            { uart_print("Reset!\r\n"); while (1); }
void undef_handler(void)            { uart_print("Undefined Instruction!\r\n"); while (1); }
void svc_handler(void)              { uart_print("Supervisor Call (SVC)!\r\n"); while (1); }
void prefetch_abort_handler(void)   { uart_print("Prefetch Abort!\r\n"); while (1); }
void data_abort_handler(void)       { uart_print("Data Abort!\r\n"); while (1); }
void reserved_handler(void)         { uart_print("Reserved!\r\n"); while (1); }
void irq_handler(void)              { uart_print("IRQ!\r\n"); while (1); }
void fiq_handler(void)              { uart_print("FIQ!\r\n"); while (1); }
