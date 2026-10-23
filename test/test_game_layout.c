/* Real game/audio apps with a renderer that rejects off-screen geometry. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "apps/registry.h"
#include "hal/display/display.h"
#include "ui/theme.h"
#include "ui/widgets.h"
#include "nvs.h"

static uint32_t now, seed = 1;
static unsigned rectangles, text_calls;
static int tone;
static bool key_down;
uint32_t esp_random(void) { seed = seed * 1664525u + 1013904223u; return seed; }
uint32_t hardware_millis(void) { return now; }
void buzzer_play(int frequency) { tone = frequency; }
void buzzer_stop(void) { tone = 0; }
bool button_pressed(shell_key_t key) { return key == KEY_A && key_down; }
void shell_notify(const char *message) { (void)message; }
void shell_edit(const char *title, const char *initial, size_t limit, void (*done)(const char *)) {
    (void)title; (void)initial; (void)limit; (void)done;
}
esp_err_t nvs_open(const char *name, int mode, nvs_handle_t *handle) {
    assert(!strcmp(name, "games")); (void)mode; *handle = 1; return ESP_OK;
}
esp_err_t nvs_get_u32(nvs_handle_t handle, const char *key, uint32_t *value) {
    (void)handle; (void)key; *value = 0; return ESP_OK;
}
esp_err_t nvs_set_u32(nvs_handle_t handle, const char *key, uint32_t value) {
    (void)handle; (void)value; assert(!strcmp(key, "snake_best") || !strcmp(key, "t48_best")); return ESP_OK;
}
esp_err_t nvs_commit(nvs_handle_t handle) { (void)handle; return ESP_OK; }
void nvs_close(nvs_handle_t handle) { (void)handle; }

static void bounds(int x, int y, int width, int height) {
    if (x < 0 || y < 0 || width <= 0 || height <= 0 ||
        x + width > LCD_WIDTH || y + height > LCD_HEIGHT)
        fprintf(stderr, "Off-screen rectangle: %d,%d %dx%d on %dx%d\n", x, y, width, height, LCD_WIDTH, LCD_HEIGHT);
    assert(x >= 0 && y >= 0 && width > 0 && height > 0);
    assert(x + width <= LCD_WIDTH && y + height <= LCD_HEIGHT);
}
void display_fill_rect(int x, int y, int width, int height, uint16_t color) {
    (void)color; bounds(x, y, width, height); rectangles++;
}
void display_rect(int x, int y, int width, int height, uint16_t color) {
    display_fill_rect(x, y, width, height, color);
}
int display_text_width(const char *text, int scale) {
    return text[0] ? (int)strlen(text) * DISPLAY_CHAR_WIDTH * scale - scale : 0;
}
int display_text(int x, int y, uint16_t color, int scale, const char *text) {
    if (!text[0]) return x;
    (void)color; bounds(x, y, display_text_width(text, scale), DISPLAY_CHAR_HEIGHT * scale);
    text_calls++; return x + (int)strlen(text) * DISPLAY_CHAR_WIDTH * scale;
}
void display_text_fit(int x, int y, int width, uint16_t color, int scale, const char *text) {
    (void)color; (void)text; bounds(x, y, width, DISPLAY_CHAR_HEIGHT * scale); text_calls++;
}
void ui_text_center(int y, uint16_t color, int scale, const char *text) {
    display_text((LCD_WIDTH - display_text_width(text, scale)) / 2, y, color, scale, text);
}
void ui_divider(int y) { bounds(UI_MARGIN, y, LCD_WIDTH - 2 * UI_MARGIN, 1); }
void ui_progress(int x, int y, int width, int height, int percent, uint16_t color) {
    (void)color; assert(percent >= 0 && percent <= 100); bounds(x, y, width, height);
}
void ui_info_row(int y, const char *label, const char *value) {
    display_text(UI_MARGIN, y, COLOR_MUTED, 1, label);
    display_text(62, y, COLOR_TEXT, 1, value);
}
void ui_menu(int y, int height, int count, int selected, tm_option *options) {
    (void)options; assert(selected >= 0 && selected < count); bounds(0, y, LCD_WIDTH, height);
}
int ui_menu_move(int selected, int count, int delta) { return (selected + count + delta) % count; }

static void audio_layout(void) {
#if BOARD_HAS_BUZZER
    sound_app.input(KEY_RIGHT); sound_app.input(KEY_A); sound_app.draw();
    assert(tone == 1100);
    now += 200; sound_app.tick(now); assert(tone == 0); sound_app.draw();
    sound_app.leave();
    morse_app.enter(); morse_app.draw();
    /* Playback, chart, then raw straight-key input, including decoded text. */
    for (int i = 0; i < 3; i++) morse_app.input(KEY_DOWN);
    morse_app.input(KEY_A);
    for (int i = 0; i < 100; i++) { now += 50; morse_app.tick(now); morse_app.draw(); }
    morse_app.input(KEY_DOWN); morse_app.input(KEY_A); morse_app.draw();
    morse_app.input(KEY_B); morse_app.enter(); morse_app.input(KEY_A); morse_app.draw();
    key_down = true; morse_app.tick(now); morse_app.draw(); assert(tone == 700);
#if BOARD_LIMITED_INPUT
    now += 500; morse_app.input(KEY_B); morse_app.tick(now);
    assert(tone == 700); /* The OK hold event must not cut off a slow dash. */
#endif
    now += 100; key_down = false; morse_app.tick(now); morse_app.draw();
    now += 400; morse_app.tick(now); morse_app.draw();
#if BOARD_LIMITED_INPUT
    morse_app.input(KEY_UP); morse_app.draw();
#endif
    morse_app.leave(); assert(tone == 0);
#endif
}

int main(void) {
    snake_app.init(); snake_app.enter(); snake_app.draw();
    snake_app.input(KEY_RIGHT);
    for (int frame = 0; frame < 300; frame++) {
        now += 250; snake_app.tick(now); snake_app.draw();
        if (frame % 30 == 0) snake_app.input(KEY_A);
    }
    snake_app.suspend(); snake_app.draw(); snake_app.leave();
    twenty48_app.init(); twenty48_app.enter(); twenty48_app.draw();
    for (int frame = 0; frame < 1000; frame++) {
        twenty48_app.input((shell_key_t)(esp_random() % 4));
        twenty48_app.draw();
    }
    twenty48_app.suspend(); twenty48_app.leave();
    audio_layout();
    assert(rectangles > 1000 && text_calls > 1000);
    printf("Games and audio pages fit %dx%d\n", LCD_WIDTH, LCD_HEIGHT);
}
