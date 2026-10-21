#pragma once
#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Board-selected display; accepts logical UI rows in RGB565. */
esp_err_t lcd_panel_init(void);

/* Write `rows` full-width rows starting at `y`. Pixels are big-endian RGB565
   and must be DMA-capable. Blocks until the transfer has completed. */
void lcd_panel_write_rows(int y, int rows, const uint16_t *pixels);

/* Backlight or contrast, 1-100 %; ignored without BOARD_HAS_BRIGHTNESS. */
void lcd_panel_set_brightness(uint8_t percent);

#ifdef __cplusplus
}
#endif
