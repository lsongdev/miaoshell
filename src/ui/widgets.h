#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Geometry and colours of one list row, handed to the row callback. */
typedef struct {
    int x, y, w;
    bool selected;
    uint16_t fg, muted;
} ui_row_t;

typedef void (*ui_row_fn)(int index, const ui_row_t *row, void *ctx);

/* `clock` is centred; pass NULL to leave it out. */
void ui_status_bar(const char *title, const char *clock, int signal_bars);

/* Transient message bar drawn over the bottom of the content. */
void ui_toast(const char *message);

/* Scrolling list of `count` rows that keeps `selected` visible. */
void ui_list(int y, int rows, int count, int selected, ui_row_fn draw_row, void *ctx);
void ui_row_label(const ui_row_t *row, uint16_t color, const char *label);
void ui_row_value(const ui_row_t *row, uint16_t color, const char *value);
void ui_row_chevron(const ui_row_t *row);

/* Coloured dot followed by a line of text, for connection state headers. */
void ui_status_line(int y, uint16_t dot, const char *text);
void ui_info_row(int y, const char *label, const char *value);
void ui_divider(int y);
void ui_text_center(int y, uint16_t color, int scale, const char *text);
void ui_progress(int x, int y, int w, int h, int percent, uint16_t color);

void ui_signal_icon(int x, int y, int bars, uint16_t on, uint16_t off);
void ui_lock_icon(int x, int y, uint16_t color);
int ui_rssi_bars(int rssi);

#ifdef __cplusplus
}
#endif
