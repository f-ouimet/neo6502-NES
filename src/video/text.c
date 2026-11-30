/*
 * 8x8 text drawn into video_framebuffer
 *
 * The font is font8x8_basic.h by Daniel Hepper (public domain, from the IBM
 * VGA font), vendored in lib/font8x8: 8 bytes per character, one per row,
 * least significant bit = leftmost pixel.
 */

#include "text.h"

#include "font8x8_basic.h"

void text_draw_char(int x, int y, char c, uint16_t fg, uint16_t bg) {
  unsigned char ch = (unsigned char)c;
  if (ch < 32 || ch > 126) // control characters are blank in the font
    ch = '?';
  char const *glyph = font8x8_basic[ch];

  for (int row = 0; row < FONT_H; row++) {
    int const py = y + row;
    if (py < 0 || py >= NES_HEIGHT)
      continue;
    uint8_t const bits = (uint8_t)glyph[row];
    for (int col = 0; col < FONT_W; col++) {
      int const px = x + col;
      if (px >= 0 && px < NES_WIDTH)
        video_framebuffer[py][px] = (bits >> col) & 1 ? fg : bg;
    }
  }
}

void text_draw_string(int x, int y, const char *s, uint16_t fg, uint16_t bg) {
  int cx = x;
  for (; *s; s++) {
    if (*s == '\n') {
      cx = x;
      y += FONT_H;
      continue;
    }
    text_draw_char(cx, y, *s, fg, bg);
    cx += FONT_W;
  }
}
