#ifndef TEXT_H_
#define TEXT_H_
/*
 * 8x8 text drawn into video_framebuffer (for the emulator's menus)
 */
#include <stdint.h>

#include "video.h"

#define FONT_W 8
#define FONT_H 8

// Character grid on the NES picture: character (col, row) is at pixel
// (col * FONT_W, row * FONT_H)
#define TEXT_COLS (NES_WIDTH / FONT_W)
#define TEXT_ROWS (NES_HEIGHT / FONT_H)

// Draw one character with its top-left corner at pixel (x, y). fg and bg are
// RGB565 colours. Characters outside printable ASCII (32..126) show as '?';
// pixels outside the picture are clipped.
void text_draw_char(int x, int y, char c, uint16_t fg, uint16_t bg);

// Draw a string from pixel (x, y); '\n' goes back to x on the next line.
void text_draw_string(int x, int y, const char *s, uint16_t fg, uint16_t bg);

#endif
