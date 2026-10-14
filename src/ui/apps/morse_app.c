/* Morse code: straight-key practice with live decoding, message playback
   through the buzzer, and a code chart. */
#include <stdio.h>
#include <string.h>
#include "ui/app.h"
#include "ui/theme.h"
#include "ui/widgets.h"
#include "hal/display.h"
#include "hal/hardware.h"
#include "services/morse.h"

#define TONE_HZ 700
#define WPM_MIN 5
#define WPM_MAX 30
#define MESSAGE_MAX 48
#define KEYED_MAX 64
#define KEYED_COLUMNS 13   /* Characters per line at scale 2. */

typedef enum { PAGE_MENU, PAGE_KEY, PAGE_CHART } page_t;
typedef enum { ITEM_KEY, ITEM_MESSAGE, ITEM_SPEED, ITEM_PLAY, ITEM_CHART, ITEM_COUNT } item_t;

static page_t page;
static int selected;
static int wpm = 12;
static char message[MESSAGE_MAX + 1] = "SOS";
static morse_player_t player;
static morse_keyer_t keyer;
static char keyed[KEYED_MAX + 1];
static size_t keyed_length;
static bool sounding;

static void tone(bool on)
{
    if (on == sounding) return;
    sounding = on;
    if (on) buzzer_play(TONE_HZ);
    else buzzer_stop();
}

static void stop_playback(void)
{
    morse_player_stop(&player);
    tone(false);
}

static void append_keyed(char c)
{
    if (c == ' ' && (!keyed_length || keyed[keyed_length - 1] == ' ')) return;
    if (keyed_length == KEYED_MAX) memmove(keyed, keyed + 1, --keyed_length);
    keyed[keyed_length++] = c;
    keyed[keyed_length] = 0;
}

static void set_message(const char *value) { snprintf(message, sizeof(message), "%s", value); }

static void set_speed(int value)
{
    wpm = value < WPM_MIN ? WPM_MIN : value > WPM_MAX ? WPM_MAX : value;
    player.unit_ms = morse_unit_ms(wpm);
}

static void toggle_playback(void)
{
    if (player.running) { stop_playback(); return; }
    if (!morse_duration_units(message)) { shell_notify("Nothing to play"); return; }
    morse_player_start(&player, message, morse_unit_ms(wpm), hardware_millis());
}

static void enter(void)
{
    page = PAGE_MENU;
    selected = 0;
}

static void leave(void)
{
    stop_playback();
    tone(false);
}

static void tick(uint32_t now)
{
    if (page == PAGE_KEY) {
        bool down = button_pressed(KEY_A);
        tone(down);
        char c = morse_keyer_update(&keyer, down, now);
        if (c) append_keyed(c);
    } else if (player.running) {
        morse_player_update(&player, now);
        tone(player.tone);
    }
}

static bool key_input(shell_key_t key)
{
    switch (key) {
    case KEY_B:
        tone(false);
        page = PAGE_MENU;
        break;
    case KEY_LEFT:   /* Drop the pending symbols first, then the last character. */
        if (keyer.length) morse_keyer_clear(&keyer);
        else if (keyed_length) keyed[--keyed_length] = 0;
        break;
    case KEY_RIGHT:
        morse_keyer_clear(&keyer);
        keyed_length = 0;
        keyed[0] = 0;
        break;
    default:
        break;   /* A is read directly in tick(). */
    }
    return true;
}

static bool menu_input(shell_key_t key)
{
    if (key == KEY_B) {
        if (!player.running) return false;
        stop_playback();
        return true;
    }
    if (key == KEY_UP) selected = (selected + ITEM_COUNT - 1) % ITEM_COUNT;
    if (key == KEY_DOWN) selected = (selected + 1) % ITEM_COUNT;
    if (selected == ITEM_SPEED) {
        if (key == KEY_LEFT) set_speed(wpm - 1);
        if (key == KEY_RIGHT) set_speed(wpm + 1);
        return true;
    }
    if (key != KEY_A && key != KEY_RIGHT) return true;
    switch (selected) {
    case ITEM_KEY:
        stop_playback();
        morse_keyer_init(&keyer, morse_unit_ms(wpm));
        page = PAGE_KEY;
        break;
    case ITEM_MESSAGE:
        stop_playback();
        shell_edit("Message", message, MESSAGE_MAX, false, set_message);
        break;
    case ITEM_PLAY: toggle_playback(); break;
    case ITEM_CHART: page = PAGE_CHART; break;
    }
    return true;
}

static bool input(shell_key_t key)
{
    switch (page) {
    case PAGE_KEY: return key_input(key);
    case PAGE_CHART:
        if (key == KEY_B) page = PAGE_MENU;
        return true;
    default: return menu_input(key);
    }
}

/* Draws a code as dots and dashes; symbol `highlight` (or -1) in `active`. */
static int draw_code(int x, int y, const char *code, int scale, uint16_t color, int highlight, uint16_t active)
{
    for (int i = 0; code[i]; i++) {
        int w = (code[i] == '-' ? 3 : 1) * scale;
        display_fill_rect(x, y, w, scale, i == highlight ? active : color);
        x += w + scale;
    }
    return x;
}

static int code_width(const char *code, int scale)
{
    int w = 0;
    for (const char *s = code; *s; s++) w += (*s == '-' ? 4 : 2) * scale;
    return w ? w - scale : 0;
}

static void draw_menu_row(int index, const ui_row_t *row, void *ctx)
{
    (void)ctx;
    char value[16];
    int value_x = row->x + 62;
    switch (index) {
    case ITEM_KEY: ui_row_label(row, row->fg, "Key practice"); ui_row_chevron(row); break;
    case ITEM_MESSAGE:
        display_text(row->x + 6, row->y + 4, row->muted, 1, "Message");
        display_text_fit(value_x, row->y + 4, row->x + row->w - 6 - value_x,
                         message[0] || row->selected ? row->fg : COLOR_MUTED, 1, message[0] ? message : "(empty)");
        break;
    case ITEM_SPEED:
        display_text(row->x + 6, row->y + 4, row->muted, 1, "Speed");
        snprintf(value, sizeof(value), row->selected ? "< %d WPM >" : "%d WPM", wpm);
        display_text(value_x, row->y + 4, row->fg, 1, value);
        break;
    case ITEM_PLAY:
        ui_row_label(row, row->selected ? row->fg : player.running ? COLOR_DANGER : COLOR_ACCENT,
                     player.running ? "Stop" : "Play message");
        break;
    case ITEM_CHART: ui_row_label(row, row->fg, "Code chart"); ui_row_chevron(row); break;
    }
}

static void draw_menu(void)
{
    ui_list(UI_LIST_Y, ITEM_COUNT, ITEM_COUNT, selected, draw_menu_row, NULL);
    ui_divider(UI_LIST_Y + ITEM_COUNT * UI_ROW_H + 3);
    int y = UI_LIST_Y + ITEM_COUNT * UI_ROW_H + 9;

    if (player.running) {
        char c = message[player.pos];
        const char *code = c ? morse_encode(c) : NULL;
        char letter[2] = {c && c != ' ' ? c : 0, 0};
        if (letter[0] >= 'a' && letter[0] <= 'z') letter[0] -= 'a' - 'A';
        display_text(UI_MARGIN, y, COLOR_TEXT, 2, letter);
        if (code) draw_code(UI_MARGIN + 20, y + 5, code, 3, COLOR_DIVIDER, player.tone ? (int)player.symbol : -1, COLOR_ACCENT);
        size_t length = strlen(message);
        ui_progress(UI_MARGIN, 124, LCD_WIDTH - UI_MARGIN * 2, 2, length ? (int)(player.pos * 100 / length) : 0, COLOR_ACCENT);
        return;
    }
    char value[24];
    uint32_t ms = morse_duration_units(message) * morse_unit_ms(wpm);
    snprintf(value, sizeof(value), "%u.%u s", (unsigned)(ms / 1000), (unsigned)(ms % 1000 / 100));
    ui_info_row(y, "Duration", value);
    snprintf(value, sizeof(value), "%u ms", (unsigned)morse_unit_ms(wpm));
    ui_info_row(y + UI_LINE_H, "Dot", value);
}

static void draw_key(void)
{
    /* Decoded text, wrapped at a fixed width; the last two lines are shown. */
    int lines = (int)(keyed_length / KEYED_COLUMNS) + 1;
    int first = lines > 2 ? lines - 2 : 0;
    int cursor_x = UI_MARGIN, cursor_y = 22;
    for (int line = first; line < lines; line++) {
        char text[KEYED_COLUMNS + 1];
        size_t start = (size_t)line * KEYED_COLUMNS;
        size_t n = keyed_length - start < KEYED_COLUMNS ? keyed_length - start : KEYED_COLUMNS;
        memcpy(text, keyed + start, n);
        text[n] = 0;
        int y = 22 + (line - first) * 20;
        cursor_x = display_text(3, y, COLOR_TEXT, 2, text);
        cursor_y = y;
    }
    if (!keyed_length) ui_text_center(28, COLOR_MUTED, 1, "Hold A to key");
    else display_fill_rect(cursor_x, cursor_y, 2, 14, COLOR_ACCENT);

    ui_divider(64);
    if (keyer.length) {
        draw_code((LCD_WIDTH - code_width(keyer.code, 4)) / 2, 74, keyer.code, 4, COLOR_TEXT, -1, 0);
        char guess[2] = {keyer.overflow ? 0 : morse_decode(keyer.code), 0};
        if (!guess[0]) guess[0] = '?';
        ui_text_center(88, guess[0] == '?' ? COLOR_MUTED : COLOR_ACCENT, 2, guess);
    }

    char speed[12];
    snprintf(speed, sizeof(speed), "%d WPM", wpm);
    display_text(UI_MARGIN, 116, COLOR_MUTED, 1, speed);
    bool down = button_pressed(KEY_A);
    int x = LCD_WIDTH - UI_MARGIN - 8;
    if (down) display_fill_rect(x, 115, 8, 8, COLOR_ACCENT);
    else display_rect(x, 115, 8, 8, COLOR_DIVIDER);
}

static void draw_chart(void)
{
    static const char symbols[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
    for (int i = 0; symbols[i]; i++) {
        int x = (i / 12) * 53 + 4, y = 19 + (i % 12) * 9;
        char letter[2] = {symbols[i], 0};
        display_text(x, y, COLOR_ACCENT, 1, letter);
        draw_code(x + 10, y + 3, morse_encode(symbols[i]), 2, COLOR_TEXT, -1, 0);
    }
}

static void draw(void)
{
    switch (page) {
    case PAGE_KEY: draw_key(); break;
    case PAGE_CHART: draw_chart(); break;
    default: draw_menu(); break;
    }
}

const app_t morse_app = {
    .title = "Morse",
    .enter = enter,
    .leave = leave,
    .tick = tick,
    .input = input,
    .draw = draw,
};
