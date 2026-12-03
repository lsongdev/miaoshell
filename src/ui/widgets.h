#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <tinymenu.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Transient message bar drawn over the bottom of the content. */
void ui_toast(const char *message);

/* Options and their strings must remain valid until the next call. */
void ui_context_init(tm_ui *ui, uint8_t *buffer, int height);
int ui_menu_move(int selected, int count, int delta);
void ui_menu(int y, int height, int count, int selected, tm_option *options);
/* Half-open range of rows intersecting the last rendered list viewport.
   The range is empty during the entry animation. */
tm_list_range ui_menu_with_viewport(int y, int height, int count, int selected, tm_option *options);
void ui_bitmap(const tm_fb *fb, int y);

/* Coloured dot followed by a line of text, for connection state headers. */
void ui_status_line(int y, uint16_t dot, const char *text);
void ui_info_row(int y, const char *label, const char *value);
void ui_divider(int y);
void ui_text_center(int y, uint16_t color, int scale, const char *text);
/* Reduce the integer font scale when needed to keep a whole value visible. */
void ui_text_center_fit(int y, uint16_t color, int preferred_scale, const char *text);
void ui_progress(int x, int y, int w, int h, int percent, uint16_t color);

void ui_lock_icon(int x, int y, uint16_t color);

#ifdef __cplusplus
}
#endif
