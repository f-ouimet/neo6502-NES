#ifndef VIDEO_H_
#define VIDEO_H_

#include <stdint.h>

// NES picture size. NTSC shows 224 of the 240 rendered lines (8 lines of
// overscan cropped at the top and bottom); build with -DNES_VIDEO_PAL for all
// 240.
#define NES_WIDTH 256
#ifdef NES_VIDEO_PAL
#define NES_HEIGHT 240
#else
#define NES_HEIGHT 224
#endif

// Framebuffer colour from 8-bit red, green, blue components
#define RGB565(r, g, b)                                                        \
  ((uint16_t)((((r) >> 3) << 11) | (((g) >> 2) << 5) | ((b) >> 3)))

// RGB565 picture sent over HDMI, centred with black borders. Core 1 reads it
// continuously, so core 0 can write it at any time (no tearing protection
// yet).
extern uint16_t video_framebuffer[NES_HEIGHT][NES_WIDTH];

// Raise the core voltage, switch clk_sys to the 252 MHz TMDS bit clock, draw a
// test pattern and start HDMI output on core 1. Call this first: peripherals
// such as the UART compute their dividers from the clock at init time.
void video_init(void);

#endif
