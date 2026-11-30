/*
 * Control of the W65C02 CPU on the Neo6502: clock (PHI2), reset, interrupts.
 *
 * cpu_init(), cpu_reset(), cpu_clk_tick() and cpu_set_irq() are altered
 * versions of wdc65C02cpu_init(), wdc65C02cpu_reset(), wdc65C02cpu_tick() and
 * wdc65C02cpu_set_irq() from the Neo6502 firmware
 * (https://github.com/paulscottrobson/neo6502-firmware,
 * core/firmware/include/system/wdc65C02cpu.h).
 * Changes: renamed, Neo6502 pin map only, output levels latched before the
 * pins become outputs, RESB held low over clock cycles, cpu_set_nmi() added.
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

#include "cpu_utils.h"
#include "mem.h"
#include "board/neo6502_pins.h"
#include <hardware/gpio.h>
#include <pico/time.h>

// Make a pin an output without a glitch: latch the level, then enable the
// driver
static void init_output(uint pin, bool level) {
  gpio_init(pin);
  gpio_put(pin, level);
  gpio_set_dir(pin, GPIO_OUT);
}

void cpu_init(void) {
  // init address and data bus (inputs until set_data() drives them)
  gpio_init_mask(DATA_MASK);

  // OE pins are active low: set them high (all transceivers disabled) before
  // they start driving
  gpio_init_mask(OE_MASK);
  gpio_set_mask(OE_MASK);
  gpio_set_dir_out_masked(OE_MASK);

  gpio_init(RW_PIN);
  gpio_set_dir(RW_PIN, GPIO_IN);

  init_output(CLK_PIN, 1);
  init_output(IRQ_PIN, 1); // inactive
  init_output(NMI_PIN, 1); // inactive
  init_output(RESET_PIN, 0);

  cpu_reset();
}

void cpu_reset(void) {
  // The W65C02S needs RESB low for at least two PHI2 cycles
  gpio_put(RESET_PIN, 0);
  for (int i = 0; i < 8; i++) {
    gpio_put(CLK_PIN, 0);
    sleep_us(1);
    gpio_put(CLK_PIN, 1);
    sleep_us(1);
  }
  gpio_put(RESET_PIN, 1);
}

// set clock low then high
void cpu_clk_tick(uint16_t *addr, bool *rw) {
  gpio_put(CLK_PIN, 0);
  *addr = get_address();
  *rw = gpio_get(RW_PIN);
  gpio_put(CLK_PIN, 1);
}

void cpu_set_irq(bool asserted) { gpio_put(IRQ_PIN, !asserted); }

void cpu_set_nmi(bool asserted) { gpio_put(NMI_PIN, !asserted); }
