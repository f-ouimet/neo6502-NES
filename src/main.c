#include "board/neo6502_pins.h"
#include "cpu/cpu_utils.h"
#include "cpu/mem.h"
#include "usb/msc_driver.h"
#include "video/text.h"
#include "video/video.h"

#include <hardware/gpio.h>
#include <pico/stdlib.h>
#include <stdio.h>
#include <tusb.h>

// LDA #$42 ; STA $2000, started through the reset vector
static void load_test_program(uint8_t *ram) {
  ram[0x8000] = 0xA9;
  ram[0x8001] = 0x42;
  ram[0x8002] = 0x8D;
  ram[0x8003] = 0x00;
  ram[0x8004] = 0x20;
  // reset vector
  ram[0xFFFC] = 0x00;
  ram[0xFFFD] = 0x80;
}

// Title and every glyph of the font, over the video test pattern
static void text_test(void) {
  uint16_t const white = RGB565(255, 255, 255);
  uint16_t const black = RGB565(0, 0, 0);
  text_draw_string(FONT_W, FONT_H, "neo6502-NES", white, black);
  for (int c = 32; c < 127; c++) {
    int const i = c - 32;
    text_draw_char(FONT_W * (1 + i % 30), FONT_H * (3 + i / 30), (char)c,
                   white, black);
  }
}

int main(void) {
  // First: sets clk_sys to 252 MHz for HDMI. The UART computes its baud rate
  // divider from the clock when it is initialised, so it comes after.
  video_init();
  text_test();

  // printf -> UART0 on GPIO 28/29 (see CMakeLists.txt)
  stdio_init_all();
  printf("UART_INIT_OK\n");

  tuh_init(BOARD_TUH_RHPORT);

  gpio_init(BUZZ_PIN);
  gpio_set_dir(BUZZ_PIN, GPIO_OUT);

  uint8_t *ram = get_mem();
  load_test_program(ram);

  // resets the CPU: it reads the reset vector on the next ticks
  cpu_init();

  uint16_t addr;
  bool rw;

  while (true) {

    // tinyusb will call the appropriate callbacks depending on events
    tuh_task();
    // mount/unmount USB drives (outside of the TinyUSB callbacks)
    msc_task();

    //  test square wave to see if program halts
    gpio_put(BUZZ_PIN, 1);
    sleep_us(1000);
    gpio_put(BUZZ_PIN, 0);
    sleep_us(1000);
    gpio_put(BUZZ_PIN, 1);
    sleep_us(1000);
    gpio_put(BUZZ_PIN, 0);
    sleep_us(1000);

    // cpu tick
    cpu_clk_tick(&addr, &rw);
    // emulate mem instructions
    if (rw) {
      set_data(ram[addr]);
    } else {
      ram[addr] = get_data();
    }
  }
}
