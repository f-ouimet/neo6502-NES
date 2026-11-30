#ifndef MEM_H_
#define MEM_H_

#include <stdint.h>

// size of NES addressable memory (excluding mirroring)
#define RAM_MEM_SIZE 65536

// RAM backing the whole 65C02 address space
uint8_t *get_mem(void);

// Read the address bus (A0..A15)
uint16_t get_address(void);

// Read the data bus (a CPU write cycle)
uint8_t get_data(void);

// Drive the data bus (a CPU read cycle)
void set_data(uint8_t data);

#endif
