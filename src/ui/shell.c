#include "shell.h"
#include <stdio.h>
#include <string.h>
#include "app.h"
#include "input.h"
#include "theme.h"
#include "widgets.h"
#include "icons.h"
#include "appearance.h"
#include "firmware.h"
#include "hal/display.h"
#include "hal/hardware.h"

#define FRAME_INTERVAL_MS 10
#define NOTIFY_DURATION_MS 3000

static const app_t *const apps[] = {
    &wifi_app, &light_app, &thermometer_app, &sound_app, &morse_app,
    &games_app, &mqtt_app, &clock_app, &timer_app, &stopwatch_app, &appearance_app, &about_app,
};
#define APP_COUNT ((int)(sizeof(apps) / sizeof(apps[0])))

static const app_t *active;
static const app_t *parents[4];
static size_t parent_count;
static tm_ui home_ui;
static tm_menu_page home;
static tm_option home_options[APP_COUNT];
static uint8_t home_buffer[LCD_WIDTH * ((LCD_HEIGHT - UI_STATUS_H + 7) / 8)];
static uint32_t last_home, last_editor;
static unsigned home_revision;
static wifi_snapshot_t wifi;

static uint32_t last_frame;

static struct {
    char text[64];
    uint32_t until;
} notice;

static struct {
    bool open;
    char title[28], value[129], draft[129];
    uint8_t buffer[LCD_WIDTH * ((LCD_HEIGHT - UI_STATUS_H + 7) / 8)];
    tm_ui ui;
    tm_list_page background;
    tm_text_input_popup popup;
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
    if (limit > sizeof(editor.value) - 1) limit = sizeof(editor.value) - 1;
    snprintf(editor.value, limit + 1, "%s", initial);
    ui_context_init(&editor.ui, editor.buffer, LCD_HEIGHT - UI_STATUS_H);
    static tm_option background[] = {{.text = "", .mark = ' '}};
    tm_list_page_init(&editor.background, &editor.ui, 1, background, TM_LIST_NORMAL, NULL);
    editor.background.page.methods->in_para_init(&editor.background);
    static const char charset[] =
        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 "
        "!\"#$%&'()*+,-./:;<=>?@[\\]^_`{|}~";
    if (!tm_text_input_popup_init(&editor.popup, &editor.ui, editor.title,
                                editor.value, editor.draft, limit + 1, charset, NULL)) {
        shell_notify("Text cannot be edited");
        return;
    }
    editor.popup.secret = secret;
    tm_jump_to_page(&editor.background, &editor.popup);
    last_editor = hardware_millis();
    editor.done = done;
    editor.open = true;
}

const wifi_snapshot_t *shell_wifi(void) { return &wifi; }

/* ---- Navigation ------------------------------------------------------------ */

void shell_open_app(const app_t *app)
{
    if (active) {
        if (parent_count == sizeof(parents) / sizeof(parents[0])) {
            shell_notify("Navigation full");
            return;
        }
        parents[parent_count++] = active;
    }
    notice.text[0] = 0;
    active = app;
    if (app->enter) app->enter();
}

static void go_home(void)
{
    editor.open = false;
    if (active && active->leave) active->leave();
    while (parent_count) {
        const app_t *parent = parents[--parent_count];
        if (parent->leave) parent->leave();
    }
    active = NULL;
    notice.text[0] = 0;
}

static void close_app(void)
{
    if (active && active->leave) active->leave();
    active = parent_count ? parents[--parent_count] : NULL;
    notice.text[0] = 0;
}

static const tm_msg key_messages[KEY_NONE] = {
    TM_MSG_UP, TM_MSG_DOWN, TM_MSG_LEFT, TM_MSG_RIGHT, TM_MSG_CLICK, TM_MSG_RETURN,
};

static void editor_input(shell_key_t key)
{
    if (key < KEY_NONE && editor.popup.result == TM_TEXT_INPUT_EDITING)
        tm_ui_send(&editor.ui, key_messages[key]);
}

static void home_input(shell_key_t key)
{
    if (key < KEY_B) tm_ui_send(&home_ui, key_messages[key]);
}

static bool home_event(const tm_page *page, tm_msg msg)
{
    if (msg == TM_MSG_CLICK) {
        const tm_option *option = tm_menu_selected(page);
        if (option && option->order < APP_COUNT) shell_open_app(apps[option->order]);
    }
    return false;
}

static void dispatch(shell_key_t key)
{
    if (editor.open) editor_input(key);
    else if (!active) home_input(key);
    else if (!(active->input && active->input(key)) && key == KEY_B) close_app();
}

/* ---- Drawing --------------------------------------------------------------- */

static uint16_t elapsed(uint32_t *last)
{
    uint32_t now = hardware_millis(), delta = now - *last;
    *last = now;
    return delta > 1000 ? 1000 : delta;
}

static void draw_home(void)
{
    if (home_revision != appearance_revision()) {
        appearance_apply(&home_ui);
        tm_menu_layout layout = appearance_home_layout();
        if (tm_menu_page_layout(&home) != layout) tm_menu_page_set_layout(&home, layout);
        home_revision = appearance_revision();
    }
    tm_ui_proc(&home_ui, elapsed(&last_home));
    ui_bitmap(&home_ui.fb, UI_STATUS_H);
    const tm_option *option = tm_menu_selected(&home);
    if (option && option->order < APP_COUNT && apps[option->order]->badge) {
        const char *badge = apps[option->order]->badge();
        if (badge) ui_text_center(LCD_HEIGHT - 12, COLOR_MUTED, 1, badge);
    }
}

static void draw_editor(void)
{
    tm_ui_proc(&editor.ui, elapsed(&last_editor));
    ui_bitmap(&editor.ui.fb, UI_STATUS_H);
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
    appearance_load();
    ui_context_init(&home_ui, home_buffer, LCD_HEIGHT - UI_STATUS_H);
    for (int i = 0; i < APP_COUNT; i++)
        home_options[i] = (tm_option){.text = apps[i]->title, .icon = app_icons[i]};
    tm_menu_page_init(&home, &home_ui, APP_COUNT, home_options, appearance_home_layout(), home_event);
    home.menu.page.methods->in_para_init(&home);
    home_revision = appearance_revision();
    last_home = hardware_millis();
    for (int i = 0; i < APP_COUNT; i++)
        if (apps[i]->init) apps[i]->init();
    wifi_manager_snapshot(&wifi);
    draw();
}

static void on_input(shell_key_t key, bool long_press, void *user)
{
    bool *changed = user;
    *changed = true;
    if (long_press) {
        if (active && (editor.open || !active->back_long || !active->back_long())) go_home();
    } else dispatch(key);
}

void shell_tick(void)
{
    uint32_t now = hardware_millis();
    wifi_manager_snapshot(&wifi);
    clock_update(wifi.policy.state == NET_ONLINE);
    for (int i = 0; i < APP_COUNT; i++)
        if (apps[i]->background_tick) apps[i]->background_tick(now);
    buzzer_tick(now);
    if (active && active->tick) active->tick(now);
    bool input = false;
    buttons_poll(now, on_input, &input);
    if (!input && now - last_frame < FRAME_INTERVAL_MS) return;
    last_frame = now;
    draw();
    if (editor.open && editor.popup.result != TM_TEXT_INPUT_EDITING &&
        tm_ui_current_page(&editor.ui) == &editor.background.page) {
        bool saved = editor.popup.result == TM_TEXT_INPUT_SAVED;
        shell_edit_done_t done = editor.done;
        char value[sizeof(editor.value)];
        memcpy(value, editor.value, sizeof(value));
        editor.open = false;
        /* A completion may immediately open the next editor (SSID -> password). */
        if (saved && done) done(value);
    }
}
