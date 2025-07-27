#ifndef VECTORS_H
#define VECTORS_H

void vectors_init(void);

// Exception/interrupt handler prototypes:
void reset_handler(void);
void undef_handler(void);
void svc_handler(void);
void prefetch_abort_handler(void);
void data_abort_handler(void);
void reserved_handler(void);
void irq_handler(void);
void fiq_handler(void);

#endif
