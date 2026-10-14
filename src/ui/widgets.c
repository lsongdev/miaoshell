#include "widgets.h"
#include <string.h>
#include "theme.h"
#include "hal/display.h"

#define TEXT_PAD 4   /* Vertical offset of text inside a UI_ROW_H row. */

void ui_status_bar(const char *title, const char *clock, int signal_bars)
{
    display_fill_rect(0, 0, LCD_WIDTH, UI_STATUS_H - 1, COLOR_SURFACE);
    display_hline(0, UI_STATUS_H - 1, LCD_WIDTH, COLOR_DIVIDER);
    int title_end = 125;
    if (clock) {
        int x = (LCD_WIDTH - display_text_width(clock, 1)) / 2;
        display_text(x, 4, COLOR_TEXT, 1, clock);
        title_end = x - 4;
    }
    display_text_fit(5, 4, title_end - 5, COLOR_TEXT, 1, title);
    ui_signal_icon(129, 3, signal_bars, COLOR_ACCENT, COLOR_DIVIDER);
    /* No battery sense line is wired, so the level is shown as unknown. */
    display_rect(144, 3, 11, 9, COLOR_MUTED);
    display_fill_rect(155, 5, 2, 5, COLOR_MUTED);
    display_text(147, 4, COLOR_MUTED, 1, "?");
}

void ui_toast(const char *message)
{
    int y = LCD_HEIGHT - UI_TOAST_H;
    display_fill_rect(0, y, LCD_WIDTH, UI_TOAST_H, COLOR_SURFACE);
    display_hline(0, y, LCD_WIDTH, COLOR_DIVIDER);
    display_fill_rect(0, y + 1, 3, UI_TOAST_H - 1, COLOR_ACCENT);
    display_text_fit(7, y + 3, LCD_WIDTH - 10, COLOR_TEXT, 1, message);
}

static void scrollbar(int x, int y, int h, int first, int visible, int count)
{
    int thumb = h * visible / count;
    if (thumb < 6) thumb = 6;
    int offset = (h - thumb) * first / (count - visible);
    display_fill_rect(x, y, 2, h, COLOR_SURFACE);
    display_fill_rect(x, y + offset, 2, thumb, COLOR_MUTED);
}

void ui_list(int y, int rows, int count, int selected, ui_row_fn draw_row, void *ctx)
{
    int first = selected >= rows ? selected - rows + 1 : 0;
    bool scrolls = count > rows;
    int width = LCD_WIDTH - 4 - (scrolls ? 4 : 0);
    for (int i = first; i < count && i < first + rows; i++) {
        ui_row_t row = {.x = 2, .y = y + (i - first) * UI_ROW_H, .w = width, .selected = i == selected};
        row.fg = row.selected ? COLOR_ON_ACCENT : COLOR_TEXT;
        row.muted = row.selected ? COLOR_ON_ACCENT : COLOR_MUTED;
        if (row.selected) display_fill_rect(row.x, row.y, row.w, UI_ROW_H - 1, COLOR_ACCENT);
        draw_row(i, &row, ctx);
    }
    if (scrolls) scrollbar(LCD_WIDTH - 4, y, rows * UI_ROW_H - 1, first, rows, count);
}

void ui_row_label(const ui_row_t *row, uint16_t color, const char *label)
{
    display_text_fit(row->x + 6, row->y + TEXT_PAD, row->w - 12, color, 1, label);
}

void ui_row_value(const ui_row_t *row, uint16_t color, const char *value)
{
    int x = row->x + row->w - 6 - display_text_width(value, 1);
    display_text(x, row->y + TEXT_PAD, color, 1, value);
}

void ui_row_chevron(const ui_row_t *row)
{
    display_text(row->x + row->w - 11, row->y + TEXT_PAD, row->muted, 1, ">");
}

void ui_status_line(int y, uint16_t dot, const char *text)
{
    display_fill_rect(UI_MARGIN + 1, y + 1, 3, 5, dot);
    display_fill_rect(UI_MARGIN, y + 2, 5, 3, dot);
    display_text_fit(UI_MARGIN + 9, y, LCD_WIDTH - UI_MARGIN * 2 - 9, COLOR_TEXT, 1, text);
}

void ui_info_row(int y, const char *label, const char *value)
{
    display_text(UI_MARGIN, y, COLOR_MUTED, 1, label);
    display_text_fit(62, y, LCD_WIDTH - 62 - UI_MARGIN, COLOR_TEXT, 1, value);
}

void ui_divider(int y) { display_hline(UI_MARGIN, y, LCD_WIDTH - UI_MARGIN * 2, COLOR_DIVIDER); }

void ui_text_center(int y, uint16_t color, int scale, const char *text)
{
    display_text((LCD_WIDTH - display_text_width(text, scale)) / 2, y, color, scale, text);
}

void ui_progress(int x, int y, int w, int h, int percent, uint16_t color)
{
    if (percent < 0) percent = 0;
    if (percent > 100) percent = 100;
    display_fill_rect(x, y, w, h, COLOR_SURFACE);
    display_fill_rect(x, y, w * percent / 100, h, color);
}

void ui_signal_icon(int x, int y, int bars, uint16_t on, uint16_t off)
{
    for (int i = 0; i < 3; i++) {
        int h = 3 + i * 3;
        display_fill_rect(x + i * 4, y + 9 - h, 3, h, i < bars ? on : off);
    }
}

void ui_lock_icon(int x, int y, uint16_t color)
{
    display_rect(x + 1, y, 3, 4, color);
    display_fill_rect(x, y + 3, 5, 4, color);
}

int ui_rssi_bars(int rssi) { return rssi > -55 ? 3 : rssi > -75 ? 2 : 1; }
