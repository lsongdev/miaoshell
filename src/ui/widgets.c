#include "widgets.h"
#include <string.h>
#include "theme.h"
#include "appearance.h"
#include "hal/display.h"

#include "hal/hardware.h"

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

static void flush_composited(const tm_fb *fb, int16_t first, int16_t end, void *user)
{
    /* The shell composites the cached bitmap with status, app content and toast. */
    (void)fb; (void)first; (void)end; (void)user;
}

void ui_context_init(tm_ui *ui, uint8_t *buffer, int height)
{
    tm_ui_init(ui, buffer, LCD_WIDTH, height, flush_composited, NULL);
    appearance_apply(ui);
}

void ui_bitmap(const tm_fb *fb, int y)
{
    uint16_t pixels[LCD_WIDTH * 8];
    for (int row = 0; row < fb->h; row += 8) {
        int n = fb->h - row < 8 ? fb->h - row : 8;
        tm_fb_expand16(fb, row, n, 1, COLOR_TEXT, COLOR_BG, pixels);
        display_blit(y + row, n, pixels);
    }
}

int ui_menu_move(int selected, int count, int delta)
{
    if (count <= 0) return 0;
    int next = selected + delta;
    if (appearance_params()->loop_param[TM_LOOP_LIST]) return (next % count + count) % count;
    return next < 0 ? 0 : next >= count ? count - 1 : next;
}

void ui_menu(int y, int height, int count, int selected, tm_option *options)
{
    static uint8_t buffer[LCD_WIDTH * ((LCD_HEIGHT + 7) / 8)];
    static tm_ui ui;
    static tm_list_page list;
    static tm_option *previous;
    static int previous_height, previous_count;
    static uint32_t last;
    static unsigned revision;
    uint32_t now = hardware_millis();
    if (count <= 0 || count > 255 || height <= 0 || height > LCD_HEIGHT - y) return;
    for (int i = 0; i < count; i++) options[i].order = i;
    if (previous != options || previous_height != height || previous_count != count) {
        ui_context_init(&ui, buffer, height);
        tm_list_page_init(&list, &ui, count, options, TM_LIST_NORMAL, NULL);
        list.page.methods->in_para_init(&list);
        tm_list_page_select(&list, selected);
        previous = options;
        previous_height = height;
        previous_count = count;
        revision = appearance_revision();
        last = now;
    }
    if (revision != appearance_revision()) {
        appearance_apply(&ui);
        revision = appearance_revision();
    }
    if (list.select_item != selected) tm_list_page_select(&list, selected);
    /* Values can change without input (network state, scores, playback). */
    tm_ui_invalidate(&ui);
    tm_ui_proc(&ui, now - last > UINT16_MAX ? UINT16_MAX : now - last);
    last = now;
    ui_bitmap(&ui.fb, y);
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
