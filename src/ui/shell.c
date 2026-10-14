#include "shell.h"
#include <stdio.h>
#include <string.h>
#include "app.h"
#include "input.h"
#include "theme.h"
#include "widgets.h"
#include "firmware.h"
#include "hal/display.h"
#include "hal/hardware.h"

#define FRAME_INTERVAL_MS 33
#define NOTIFY_DURATION_MS 3000

static const app_t *const apps[] = {
    &wifi_app, &light_app, &thermometer_app, &sound_app, &morse_app,
    &games_app, &buttons_app, &mqtt_app, &system_app, &about_app,
};
#define APP_COUNT ((int)(sizeof(apps) / sizeof(apps[0])))

static const app_t *active;
static int home_selected;
static wifi_snapshot_t wifi;
static back_state_t back;
static uint32_t last_frame;

static struct {
    char text[64];
    uint32_t until;
} notice;

static struct {
    bool open, secret;
    char title[28];
    keyboard_t keyboard;
    shell_edit_done_t done;
} editor;

/* ---- Services for apps ---------------------------------------------------- */

void shell_notify(const char *message)
{
    snprintf(notice.text, sizeof(notice.text), "%s", message);
    notice.until = hardware_millis() + NOTIFY_DURATION_MS;
}

static const char *current_notice(void)
{
    return notice.text[0] && (int32_t)(notice.until - hardware_millis()) > 0 ? notice.text : NULL;
}

void shell_edit(const char *title, const char *initial, size_t limit, bool secret,
                shell_edit_done_t done)
{
    snprintf(editor.title, sizeof(editor.title), "%s", title);
    keyboard_begin(&editor.keyboard, initial, limit);
    editor.secret = secret;
    editor.done = done;
    editor.open = true;
}

const wifi_snapshot_t *shell_wifi(void) { return &wifi; }

/* ---- Navigation ------------------------------------------------------------ */

static void open_app(const app_t *app)
{
    notice.text[0] = 0;
    active = app;
    if (app->enter) app->enter();
}

static void go_home(void)
{
    editor.open = false;
    if (active && active->leave) active->leave();
    active = NULL;
    notice.text[0] = 0;
}

static void editor_input(shell_key_t key)
{
    edit_result_t result = keyboard_input(&editor.keyboard, key);
    if (result == EDITING) return;
    editor.open = false;
    if (result != ACCEPTED || !editor.done) return;
    /* The callback may start another edit, which reuses the keyboard buffer. */
    char value[sizeof(editor.keyboard.text)];
    memcpy(value, editor.keyboard.text, sizeof(value));
    editor.done(value);
}

static void home_input(shell_key_t key)
{
    if (key == KEY_UP) home_selected = (home_selected + APP_COUNT - 1) % APP_COUNT;
    if (key == KEY_DOWN) home_selected = (home_selected + 1) % APP_COUNT;
    if (key == KEY_A || key == KEY_RIGHT) open_app(apps[home_selected]);
}

static void dispatch(shell_key_t key)
{
    if (editor.open) editor_input(key);
    else if (!active) home_input(key);
    else if (!(active->input && active->input(key)) && key == KEY_B) go_home();
}

/* ---- Drawing --------------------------------------------------------------- */

static void draw_home_row(int index, const ui_row_t *row, void *ctx)
{
    (void)ctx;
    const app_t *app = apps[index];
    ui_row_label(row, row->fg, app->title);
    const char *badge = app->badge ? app->badge() : NULL;
    if (badge) ui_row_value(row, row->muted, badge);
    else ui_row_chevron(row);
}

static void draw_home(void)
{
    ui_list(UI_LIST_Y, UI_LIST_ROWS, APP_COUNT, home_selected, draw_home_row, NULL);
}

static const char *const keyboard_controls[] = {"", "Space", "Del", "OK", "Back"};
static const char *const page_switch_labels[] = {"ABC", "#+=", "abc"};

static void draw_editor(void)
{
    const keyboard_t *k = &editor.keyboard;
    char count[12];
    snprintf(count, sizeof(count), "%u/%u", (unsigned)k->length, (unsigned)k->limit);
    int count_x = LCD_WIDTH - UI_MARGIN - display_text_width(count, 1);
    display_text(count_x, 19, COLOR_MUTED, 1, count);
    display_text_fit(UI_MARGIN, 19, count_x - UI_MARGIN - 6, COLOR_TEXT, 1, editor.title);

    /* Input box shows the tail of the text so the cursor stays visible. */
    display_rect(3, 29, LCD_WIDTH - 6, 14, COLOR_ACCENT);
    char visible[25];
    size_t n = k->length > 23 ? 23 : k->length;
    if (editor.secret) memset(visible, '*', n);
    else memcpy(visible, k->text + k->length - n, n);
    visible[n] = 0;
    int cursor = display_text(7, 32, COLOR_TEXT, 1, visible);
    display_fill_rect(cursor, 31, 2, 10, COLOR_ACCENT);

    const char *keys = keyboard_keys(k);
    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 10; c++) {
            int x = c * 16, y = 47 + r * 15;
            bool selected = k->row == r && k->column == c;
            if (selected) display_fill_rect(x + 1, y, 14, 14, COLOR_ACCENT);
            display_glyph(x + 6, y + 3, selected ? COLOR_ON_ACCENT : COLOR_TEXT, 1,
                          (uint8_t)keys[r * 10 + c]);
        }
    }
    for (int c = 0; c < 5; c++) {
        const char *label = c == 0 ? page_switch_labels[k->page] : keyboard_controls[c];
        bool selected = k->row == 4 && k->column == c;
        uint16_t fg = selected ? COLOR_ON_ACCENT : c == 3 ? COLOR_ACCENT : COLOR_TEXT;
        display_fill_rect(c * 32 + 1, 109, 30, 18, selected ? COLOR_ACCENT : COLOR_SURFACE);
        display_text(c * 32 + 1 + (30 - display_text_width(label, 1)) / 2, 114, fg, 1, label);
    }
}

static void draw(void)
{
    char clock[6];
    bool clock_known = clock_text(clock);
    int bars = wifi.policy.state == NET_ONLINE ? ui_rssi_bars(wifi.rssi) : 0;

    display_clear(COLOR_BG);
    ui_status_bar(active ? active->title : "XiaoMiao", clock_known ? clock : NULL, bars);
    if (editor.open) draw_editor();
    else if (active) active->draw();
    else draw_home();

    const char *message = current_notice();
    if (message) ui_toast(message);
    display_flush();
}

/* ---- Lifecycle ------------------------------------------------------------- */

void shell_splash(void)
{
    display_clear(COLOR_BG);
    ui_text_center(40, COLOR_ACCENT, 2, "XiaoMiao");
    ui_text_center(60, COLOR_TEXT, 1, "Shell");
    ui_text_center(96, COLOR_MUTED, 1, "Starting...");
    ui_text_center(108, COLOR_MUTED, 1, FIRMWARE_VERSION);
    display_flush();
}

void shell_init(void)
{
    for (int i = 0; i < APP_COUNT; i++)
        if (apps[i]->init) apps[i]->init();
    wifi_manager_snapshot(&wifi);
    draw();
}

void shell_tick(void)
{
    uint32_t now = hardware_millis();
    wifi_manager_snapshot(&wifi);
    clock_update(wifi.policy.state == NET_ONLINE);
    if (active && active->tick) active->tick(now);

    /* B is handled on release (short) or after a hold (long); other keys on press. */
    shell_key_t key = buttons_poll(now);
    bool b_held = button_pressed(KEY_B);
    back_event_t back_event = back_update(&back, b_held, now);
    if (active && back_event == BACK_LONG) {
        if (editor.open || !active->back_long || !active->back_long()) go_home();
    } else if (active && back_event == BACK_SHORT) {
        dispatch(KEY_B);
    } else if (!b_held && key != KEY_B && key != KEY_NONE) {
        dispatch(key);
    }

    bool input = key != KEY_NONE || back_event != BACK_NONE;
    if (!input && now - last_frame < FRAME_INTERVAL_MS) return;
    last_frame = now;
    draw();
}
