#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Off-screen RGB565 framebuffer. Drawing calls clip to the screen and only
   touch memory; display_flush() sends the rows that changed to the panel. */

#define DISPLAY_CHAR_WIDTH 6    /* 5 px glyph + 1 px spacing, at scale 1 */
#define DISPLAY_CHAR_HEIGHT 8

/* Code page 437 glyphs available through display_glyph(). */
#define DISPLAY_GLYPH_ARROW_RIGHT 0x10
#define DISPLAY_GLYPH_DEGREE 0xf8
#define DISPLAY_GLYPH_CHECK 0xfb

esp_err_t display_init(void);
void display_clear(uint16_t color);
void display_fill_rect(int x, int y, int w, int h, uint16_t color);
void display_rect(int x, int y, int w, int h, uint16_t color);
void display_hline(int x, int y, int w, uint16_t color);
void display_glyph(int x, int y, uint16_t color, int scale, uint8_t code);

/* Printable ASCII only; other bytes render as '?'. Returns the x after the text. */
int display_text(int x, int y, uint16_t color, int scale, const char *text);
int display_text_width(const char *text, int scale);
/* Draws text, shortened with ".." when it is wider than max_width. */
void display_text_fit(int x, int y, int max_width, uint16_t color, int scale, const char *text);
int display_printf(int x, int y, uint16_t color, int scale, const char *format, ...)
    __attribute__((format(printf, 5, 6)));

void display_blit(int y, int rows, const uint16_t *pixels);
void display_flush(void);

#ifdef __cplusplus
}
#endif
