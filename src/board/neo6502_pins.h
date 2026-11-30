#ifndef NEO6502_PINS_H_
#define NEO6502_PINS_H_
/*
 * RP2040 GPIO assignments on the Olimex Neo6502 (same values as the
 * PICO_NEO6502 build of the Neo6502 firmware's wdc65C02cpu.h).
 *
 * GPIO 0..7 are shared by the 65C02 address and data buses through three
 * 74LVC245 transceivers; OE1..OE3 select which one drives the pins.
 */

#define DATA_MASK 0xFFu // GPIO 0..7

#define OE1_PIN 8 // A0..A7  -> GPIO 0..7 (active low)
#define OE2_PIN 9 // A8..A15 -> GPIO 0..7 (active low)
#define OE3_PIN 10 // D0..D7 <-> GPIO 0..7 (active low)
#define OE_MASK ((1u << OE1_PIN) | (1u << OE2_PIN) | (1u << OE3_PIN))

#define RW_PIN 11 // 65C02 RWB: 1 = CPU reads, 0 = CPU writes

// GPIO 12..19: HDMI TMDS pairs (olimex_rp2040_cfg in PicoDVI)

#define BUZZ_PIN 20
#define CLK_PIN 21 // 65C02 PHI2, driven by the RP2040

#define IRQ_PIN 25 // 65C02 IRQB (active low)
#define RESET_PIN 26 // 65C02 RESB (active low)
#define NMI_PIN 27 // 65C02 NMIB (active low, edge triggered)

// GPIO 28/29: UART0 TX/RX debug console (see PICO_DEFAULT_UART_* in
// CMakeLists.txt)

#endif
