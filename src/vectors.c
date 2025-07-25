#include "vectors.h"
#include <stdint.h>

// Exception handler prototypes
void reset_handler(void);
void undef_handler(void);
void svc_handler(void);
void prefetch_abort_handler(void);
void data_abort_handler(void);
void irq_handler(void);
void fiq_handler(void);

__attribute__((section(".text.vectors")))
void (* const vector_table[])(void) = {
    reset_handler,
    undef_handler,
    svc_handler,
    prefetch_abort_handler,
    data_abort_handler,
    0,                 // Reserved
    irq_handler,
    fiq_handler
};

void vectors_init(void) {
    
}
