#ifndef CPU_UTILS_H_
#define CPU_UTILS_H_
/*
 * Interface with the W65C02 CPU on the Neo6502 (see cpu_utils.c)
 */
#include <stdbool.h>
#include <stdint.h>

// Set up the bus and control pins, then reset the CPU. Load the reset vector
// (0xFFFC/0xFFFD) before the first cpu_clk_tick().
void cpu_init(void);

// Hold RESB low for a few clock cycles. The CPU fetches the reset vector
// during the following ticks.
void cpu_reset(void);

// One PHI2 cycle: clock low, sample address and R/W, clock high. The caller
// then serves the bus (set_data() for reads, get_data() for writes) before
// the next tick.
void cpu_clk_tick(uint16_t *addr, bool *rw);

// Drive the IRQB / NMIB lines (true = asserted, i.e. pin low). NMI triggers
// on the falling edge, so release it before asserting it again.
void cpu_set_irq(bool asserted);
void cpu_set_nmi(bool asserted);

#endif
