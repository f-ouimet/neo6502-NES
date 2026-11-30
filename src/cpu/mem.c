/*
 * NES memory emulation for the Neo6502: 65C02 bus access through the board's
 * 74LVC245 transceivers.
 *
 * get_address(), get_data() and set_data() are altered versions of
 * wdc65C02cpu_get_address(), wdc65C02cpu_get_data() and wdc65C02cpu_set_data()
 * from the Neo6502 firmware
 * (https://github.com/paulscottrobson/neo6502-firmware,
 * core/firmware/include/system/wdc65C02cpu.h).
 * Changes: renamed, Neo6502 pin map only, longer settle delay on reads, data
 * latched before the pins are switched to outputs, optional bus trace.
 *
 * Original notice, which its license requires to be kept:
 *
 *  ## zlib/libpng license
 *
 *  Copyright (c) 2018 Andre Weissflog
 *  This software is provided 'as-is', without any express or implied warranty.
 *  In no event will the authors be held liable for any damages arising from the
 *  use of this software.
 *  Permission is granted to anyone to use this software for any purpose,
 *  including commercial applications, and to alter it and redistribute it
 *  freely, subject to the following restrictions:
 *      1. The origin of this software must not be misrepresented; you must not
 *      claim that you wrote the original software. If you use this software in a
 *      product, an acknowledgment in the product documentation would be
 *      appreciated but is not required.
 *      2. Altered source versions must be plainly marked as such, and must not
 *      be misrepresented as being the original software.
 *      3. This notice may not be removed or altered from any source
 *      distribution.
 */

#include "mem.h"
#include "board/neo6502_pins.h"
#include <hardware/gpio.h>
#include <stdio.h>

// Build with -DNES_DEBUG_BUS=1 to print every bus access (very slow)
#ifndef NES_DEBUG_BUS
#define NES_DEBUG_BUS 0
#endif
#if NES_DEBUG_BUS
#define BUS_TRACE(...) printf(__VA_ARGS__)
#else
#define BUS_TRACE(...) ((void)0)
#endif

static uint8_t ram_mem[RAM_MEM_SIZE]; // init memory with size of NES RAM
                                      // (excluding the mirroring)

uint8_t *get_mem(void) { return ram_mem; }

// Wait for the transceiver outputs to settle after an OE goes low
// (10 cycles, ~40 ns at 252 MHz)
static inline void bus_settle(void) {
  __asm volatile("nop\n nop\n nop\n nop\n nop\n"
                 "nop\n nop\n nop\n nop\n nop\n");
}

// Read address bus of w65c02 cpu
uint16_t get_address(void) {
  gpio_set_dir_masked(DATA_MASK, 0);

  gpio_put(OE1_PIN, 0);
  bus_settle();
  uint16_t addr = gpio_get_all() & 0xFF;
  gpio_put(OE1_PIN, 1);

  gpio_put(OE2_PIN, 0);
  bus_settle();
  addr |= (gpio_get_all() << 8) & 0xFF00;
  gpio_put(OE2_PIN, 1);

  BUS_TRACE("get addr: %04x\n", addr);

  return addr;
}

// Read data bus of w65c02 cpu
uint8_t get_data(void) {
  gpio_set_dir_masked(DATA_MASK, 0);

  gpio_put(OE3_PIN, 0);
  bus_settle();
  uint8_t data = gpio_get_all() & 0xFF;
  gpio_put(OE3_PIN, 1);

  BUS_TRACE("get data: %02x\n", data);

  return data;
}

// set data bus of w65c02 cpu
void set_data(uint8_t data) {
  gpio_put_masked(DATA_MASK, data);
  gpio_set_dir_masked(DATA_MASK, DATA_MASK);

  gpio_put(OE3_PIN, 0);
  __asm volatile("nop\n nop\n");
  gpio_put(OE3_PIN, 1);

  BUS_TRACE("set data: %02x\n", data);
}
