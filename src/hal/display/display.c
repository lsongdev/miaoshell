#include "display.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "boards/board.h"
#include "font.h"
#include "lcd_panel.h"
#include "esp_heap_caps.h"

#define PIXELS (LCD_WIDTH * LCD_HEIGHT)

/* Pixels are stored byte-swapped, ready for SPI. Track changed rows instead
   of keeping a second 40 KiB framebuffer in the device's internal RAM. */
static uint16_t *frame;
static bool dirty[LCD_HEIGHT];
static bool full_refresh = true;

static inline uint16_t to_panel(uint16_t color) { return __builtin_bswap16(color); }

esp_err_t display_init(void)
{
    if (frame) return ESP_OK;
    frame = heap_caps_calloc(PIXELS, sizeof(*frame), MALLOC_CAP_DMA);
    if (!frame) return ESP_ERR_NO_MEM;
    esp_err_t err = lcd_panel_init();
    if (err != ESP_OK) {
        free(frame);
        frame = NULL;
        return err;
    }
    full_refresh = true;
    display_flush();
    return ESP_OK;
}

void display_clear(uint16_t color)
{
    uint16_t c = to_panel(color);
    for (int y = 0; y < LCD_HEIGHT; y++)
        for (int x = 0; x < LCD_WIDTH; x++) {
            uint16_t *p = frame + y * LCD_WIDTH + x;
            if (*p != c) { *p = c; dirty[y] = true; }
        }
}

void display_fill_rect(int x, int y, int w, int h, uint16_t color)
{
    int x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y;
    int x1 = x + w > LCD_WIDTH ? LCD_WIDTH : x + w;
    int y1 = y + h > LCD_HEIGHT ? LCD_HEIGHT : y + h;
    uint16_t c = to_panel(color);
    for (int row = y0; row < y1; row++) {
        uint16_t *p = frame + row * LCD_WIDTH;
        for (int col = x0; col < x1; col++)
            if (p[col] != c) { p[col] = c; dirty[row] = true; }
    }
}

void display_rect(int x, int y, int w, int h, uint16_t color)
{
    if (w <= 0 || h <= 0) return;
    display_fill_rect(x, y, w, 1, color);
    display_fill_rect(x, y + h - 1, w, 1, color);
    display_fill_rect(x, y, 1, h, color);
    display_fill_rect(x + w - 1, y, 1, h, color);
}

void display_hline(int x, int y, int w, uint16_t color) { display_fill_rect(x, y, w, 1, color); }

void display_glyph(int x, int y, uint16_t color, int scale, uint8_t code)
{
    const uint8_t *columns = &font[code * 5];
    for (int col = 0; col < 5; col++)
        for (int row = 0; row < DISPLAY_CHAR_HEIGHT; row++)
            if (columns[col] & (1 << row))
                display_fill_rect(x + col * scale, y + row * scale, scale, scale, color);
}

int display_text(int x, int y, uint16_t color, int scale, const char *text)
{
    for (; *text && x < LCD_WIDTH; text++) {
        unsigned char c = (unsigned char)*text;
        display_glyph(x, y, color, scale, c < 32 || c > 126 ? '?' : c);
        x += DISPLAY_CHAR_WIDTH * scale;
    }
    return x;
}

int display_text_width(const char *text, int scale)
{
    size_t n = strlen(text);
    /* The last glyph's spacing column is not part of the visible width. */
    return n ? (int)n * DISPLAY_CHAR_WIDTH * scale - scale : 0;
}

void display_text_fit(int x, int y, int max_width, uint16_t color, int scale, const char *text)
{
    if (scale <= 0 || max_width <= 0) return;
    if (display_text_width(text, scale) <= max_width) {
        display_text(x, y, color, scale, text);
        return;
    }
    if (max_width < display_text_width("..", scale)) {
        if (max_width >= display_text_width(".", scale))
            display_text(x, y, color, scale, ".");
        return;
    }
    int advance = DISPLAY_CHAR_WIDTH * scale;
    int keep = (max_width - display_text_width("..", scale)) / advance;
    char clipped[LCD_WIDTH / DISPLAY_CHAR_WIDTH + 3];
    if (keep < 0) keep = 0;
    if (keep > (int)sizeof(clipped) - 3) keep = (int)sizeof(clipped) - 3;
    memcpy(clipped, text, (size_t)keep);
    memcpy(clipped + keep, "..", 3);
    display_text(x, y, color, scale, clipped);
}

int display_printf(int x, int y, uint16_t color, int scale, const char *format, ...)
{
    char text[LCD_WIDTH / DISPLAY_CHAR_WIDTH + 1];
    va_list args;
    va_start(args, format);
    vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    return display_text(x, y, color, scale, text);
}

void display_blit(int y, int rows, const uint16_t *pixels)
{
    for (int row = 0; row < rows; row++)
        if (y + row >= 0 && y + row < LCD_HEIGHT)
            for (int x = 0; x < LCD_WIDTH; x++) {
                uint16_t *p = frame + (y + row) * LCD_WIDTH + x;
                uint16_t c = to_panel(pixels[row * LCD_WIDTH + x]);
                if (*p != c) { *p = c; dirty[y + row] = true; }
            }
}

void display_flush(void)
{
    int first = -1, last = -1;
    for (int y = 0; y < LCD_HEIGHT; y++) {
        if (full_refresh || dirty[y]) {
            if (first < 0) first = y;
            last = y;
        }
    }
    if (first < 0) return;
    int rows = last - first + 1;
    lcd_panel_write_rows(first, rows, frame + first * LCD_WIDTH);
    memset(dirty + first, 0, (size_t)rows * sizeof(*dirty));
    full_refresh = false;
}
