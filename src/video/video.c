/*
 * HDMI (DVI) output for the Neo6502 with PicoDVI's libdvi.
 *
 * DVI runs at 640x480p60. libdvi sends every RGB565 pixel twice horizontally
 * and every line twice vertically, so it consumes a 320x240 frame; the NES
 * picture is centred in it with black borders.
 *
 * Core 1 owns the display: libdvi's DMA interrupt calls scanline_callback()
 * once per frame line and the callback queues the next one, so core 0 never
 * services the video. Setup and callback follow PicoDVI's apps/mandelbrot
 * example (BSD-3-Clause, Copyright (c) 2021 Luke Wren).
 */

#include "video.h"

#include <hardware/clocks.h>
#include <hardware/structs/bus_ctrl.h>
#include <hardware/vreg.h>
#include <pico/multicore.h>
#include <pico/stdlib.h>
#include <string.h>

#include "common_dvi_pin_configs.h"
#include "dvi.h"

// 640x480p60 needs clk_sys = TMDS bit clock = 252 MHz; 1.2 V core voltage
// gives margin at that speed
#define DVI_TIMING dvi_timing_640x480p_60hz
#define VREG_VSEL VREG_VOLTAGE_1_20

// Frame as libdvi sees it, and where the NES picture sits in it
#define FRAME_WIDTH 320
#define FRAME_HEIGHT 240
#define BORDER_X ((FRAME_WIDTH - NES_WIDTH) / 2)
#define BORDER_Y ((FRAME_HEIGHT - NES_HEIGHT) / 2)

// Lines handed to libdvi but not encoded yet. Normally 2 or 3 are in flight;
// a slot is only reused after N_LINE_BUFS more lines.
#define N_LINE_BUFS 4

uint16_t video_framebuffer[NES_HEIGHT][NES_WIDTH] __attribute__((aligned(4)));

static struct dvi_inst dvi0;

// Full-width lines; only the middle NES_WIDTH pixels are ever written, so the
// borders stay black. Kept in RAM (not const/flash) because core 1 encodes
// from them inside an interrupt.
static uint16_t line_bufs[N_LINE_BUFS][FRAME_WIDTH] __attribute__((aligned(4)));
static uint16_t blank_line[FRAME_WIDTH] __attribute__((aligned(4)));

static const uint16_t *__not_in_flash_func(prepare_line)(uint y) {
  uint const row = y - BORDER_Y; // wraps around (huge) above the picture
  if (row >= NES_HEIGHT)
    return blank_line;

  static uint next_buf;
  uint16_t *buf = line_bufs[next_buf];
  if (++next_buf == N_LINE_BUFS) // no division in the IRQ
    next_buf = 0;
  memcpy(&buf[BORDER_X], video_framebuffer[row], sizeof(video_framebuffer[0]));
  return buf;
}

// Runs in the DMA IRQ on core 1 once per frame line: keep it short and in RAM
static void __not_in_flash_func(scanline_callback)(void) {
  // Lines libdvi has finished with: nothing to do, they are reused in order
  const uint16_t *bufptr;
  while (queue_try_remove_u32(&dvi0.q_colour_free, &bufptr))
    ;

  // Lines 0 and 1 are queued by video_init() before DVI starts
  static uint y = 2;
  bufptr = prepare_line(y);
  queue_add_blocking_u32(&dvi0.q_colour_valid, &bufptr);
  if (++y == FRAME_HEIGHT)
    y = 0;
}

static void core1_main(void) {
  dvi_register_irqs_this_core(&dvi0, DMA_IRQ_0);
  dvi_start(&dvi0);
  dvi_scanbuf_main_16bpp(&dvi0); // never returns
}

// Vertical gradient from black to red, with a white outline showing the edges
// of the NES picture on the TV
static void draw_test_pattern(void) {
  for (uint y = 0; y < NES_HEIGHT; ++y) {
    for (uint x = 0; x < NES_WIDTH; ++x) {
      bool edge = x == 0 || y == 0 || x == NES_WIDTH - 1 || y == NES_HEIGHT - 1;
      uint8_t red = (y * 255) / (NES_HEIGHT - 1);
      video_framebuffer[y][x] = edge ? RGB565(255, 255, 255) : RGB565(red, 0, 0);
    }
  }
}

void video_init(void) {
  vreg_set_voltage(VREG_VSEL);
  sleep_ms(10);
  set_sys_clock_khz(DVI_TIMING.bit_clk_khz, true);

  if (DVI_TIMING.h_active_pixels != 2 * FRAME_WIDTH ||
      DVI_TIMING.v_active_lines != DVI_VERTICAL_REPEAT * FRAME_HEIGHT)
    panic("video: FRAME_WIDTH/FRAME_HEIGHT do not match DVI_TIMING");

  dvi0.timing = &DVI_TIMING;
  dvi0.ser_cfg = olimex_rp2040_cfg; // Neo6502 HDMI connector
  dvi0.scanline_callback = scanline_callback;
  dvi_init(&dvi0, next_striped_spin_lock_num(), next_striped_spin_lock_num());

  draw_test_pattern();

  // Prime the first two lines; scanline_callback() keeps the queue fed after
  // that
  const uint16_t *bufptr = prepare_line(0);
  queue_add_blocking_u32(&dvi0.q_colour_valid, &bufptr);
  bufptr = prepare_line(1);
  queue_add_blocking_u32(&dvi0.q_colour_valid, &bufptr);

  // Core 1 has hard real-time work (TMDS encoding must keep up with the
  // HDMI DMA): give it bus priority over core 0
  hw_set_bits(&bus_ctrl_hw->priority, BUSCTRL_BUS_PRIORITY_PROC1_BITS);
  multicore_launch_core1(core1_main);
}
