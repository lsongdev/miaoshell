#pragma once
#include <stdint.h>
#include "boards/board.h"

#define RGB565(r, g, b) ((uint16_t)((((r) & 0xf8) << 8) | (((g) & 0xfc) << 3) | ((b) >> 3)))

#define COLOR_BG        RGB565(16, 20, 28)
#define COLOR_SURFACE   RGB565(28, 34, 44)
#define COLOR_DIVIDER   RGB565(52, 60, 72)
#define COLOR_TEXT      RGB565(230, 240, 255)
#define COLOR_MUTED     RGB565(132, 142, 156)
#define COLOR_ACCENT    RGB565(72, 200, 176)
#define COLOR_ON_ACCENT RGB565(8, 28, 24)
#define COLOR_SUCCESS   RGB565(96, 208, 120)
#define COLOR_WARNING   RGB565(240, 184, 64)
#define COLOR_DANGER    RGB565(236, 96, 96)

/* Pages own the full display; text pages keep a small top margin. */
#define UI_LIST_Y       0
#define UI_LIST_ROWS    ((LCD_HEIGHT - UI_LIST_Y) / UI_ROW_H)
#define UI_CONTENT_Y    3
#define UI_TOAST_H      13
#define UI_MARGIN       6
#define UI_ROW_H        16
#define UI_LINE_H       13

/* Map legacy content coordinates (16..128) onto the full display.
   Square game cells retain their size and are vertically centered. */
#define UI_LAYOUT_Y(y) (((y) - 16) * LCD_HEIGHT / 112)
#define UI_CENTERED_Y(y) ((y) + (LCD_HEIGHT - 128) / 2)
