#pragma once
#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ST7735 black-tab panel on SPI2, landscape (rotation 3), RGB565. */
esp_err_t st7735_init(void);

/* Write `rows` full-width rows starting at `y`. Pixels are big-endian RGB565
   and must be DMA-capable. Blocks until the transfer has completed. */
void st7735_write_rows(int y, int rows, const uint16_t *pixels);

#ifdef __cplusplus
}
#endif
