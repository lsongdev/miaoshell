#include "shell.h"
#include <stdio.h>
#include <string.h>
#include "app.h"
#include "input.h"
#include "keyboard.h"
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
    &wifi_app,
#if BOARD_HAS_SENSORS
    &light_app, &thermometer_app,
#endif
#if BOARD_HAS_BUZZER
    &sound_app, &morse_app,
#endif
#if !LCD_HEIGHT_COMPACT
    &snake_app, &twenty48_app,
#endif
    &mqtt_app, &clock_app, &timer_app, &stopwatch_app,
#if BOARD_HAS_SDCARD
    &files_app,
#endif
    &settings_app, &about_app,
};
#define APP_COUNT ((int)(sizeof(apps) / sizeof(apps[0])))
_Static_assert(sizeof(apps) / sizeof(apps[0]) == sizeof(app_icons) / sizeof(app_icons[0]),
               "Each home app needs an icon");

static const app_t *active;
static const app_t *parents[4];
static size_t parent_count;
static tm_ui home_ui;
static tm_menu_page home;
static tm_option home_options[APP_COUNT];
static uint8_t home_buffer[LCD_WIDTH * ((LCD_HEIGHT - UI_STATUS_H + 7) / 8)];
static uint32_t last_home;
static unsigned home_revision;
static wifi_snapshot_t wifi;

static uint32_t last_frame;
static bool drain_keys;

static bool gameplay(void) { return active && active->gameplay && active->gameplay(); }
static bool any_key_pressed(void)
{
    for (int i = 0; i < KEY_NONE; i++)
        if (button_pressed((shell_key_t)i)) return true;
    return false;
}

static struct {
    char text[64];
    uint32_t until;
} notice;

static struct {
    bool open;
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

void shell_edit(const char *title, const char *initial, size_t limit, shell_edit_done_t done)
{
    snprintf(editor.title, sizeof(editor.title), "%s", title);
    keyboard_begin(&editor.keyboard, initial, limit);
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

void shell_close_app(void)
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
#if BOARD_TWO_BUTTONS
    if (key==KEY_UP || key==KEY_DOWN) {
        keyboard_t *k=&editor.keyboard;
        int pos=k->row*10+k->column;
        pos=(pos+(key==KEY_UP ? 44 : 1))%45;
        k->row=pos/10; k->column=pos%10;
        return;
    }
#endif
    edit_result_t result = keyboard_input(&editor.keyboard, key);
    if (result == EDITING) return;
    shell_edit_done_t done = editor.done;
    /* Close before invoking callbacks, which may open another editor. */
    char value[sizeof(editor.keyboard.text)];
    memcpy(value, editor.keyboard.text, sizeof(value));
    editor.open = false;
    if (result == ACCEPTED && done) done(value);
}

static void home_input(shell_key_t key)
{
#if BOARD_LIMITED_INPUT
    if (key==KEY_UP) { tm_ui_send(&home_ui,TM_MSG_PREV); return; }
    if (key==KEY_DOWN) { tm_ui_send(&home_ui,TM_MSG_NEXT); return; }
#endif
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
    else if (!(active->input && active->input(key)) && key == KEY_B) shell_close_app();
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
    const keyboard_t *k = &editor.keyboard;
    char count[12];
    snprintf(count, sizeof(count), "%u/%u", (unsigned)k->length, (unsigned)k->limit);
    int count_x = LCD_WIDTH - UI_MARGIN - display_text_width(count, 1);
#if !LCD_HEIGHT_COMPACT
    display_text(count_x, 19, COLOR_MUTED, 1, count);
    display_text_fit(UI_MARGIN, 19, count_x - UI_MARGIN - 6, COLOR_TEXT, 1, editor.title);
#else
    (void)count_x;
#endif

#if LCD_HEIGHT_COMPACT
    size_t visible_chars=(LCD_WIDTH-6)/DISPLAY_CHAR_WIDTH;
    const char *tail=k->text+(k->length>visible_chars ? k->length-visible_chars : 0);
    display_text_fit(3,UI_STATUS_H+2,LCD_WIDTH-6,COLOR_TEXT,1,tail);
    const char *keys=keyboard_keys(k);
    if (k->row<4) {
        for (int c=0;c<10;c++) {
            int x=c*(LCD_WIDTH/10);
            bool chosen=c==k->column;
            if (chosen) display_fill_rect(x,LCD_HEIGHT-25,LCD_WIDTH/10,12,COLOR_ACCENT);
            display_glyph(x+2,LCD_HEIGHT-23,chosen ? COLOR_ON_ACCENT : COLOR_TEXT,1,keys[k->row*10+c]);
        }
        display_printf(3,LCD_HEIGHT-10,COLOR_MUTED,1,"Row %u/4",(unsigned)k->row+1);
    } else {
        static const char *const controls[]={"abc","123","Space","Del","OK"};
        display_text_fit(3,LCD_HEIGHT-23,LCD_WIDTH-6,COLOR_ACCENT,1,controls[k->column]);
    }
#else
    /* Input box shows the tail of the text so the cursor stays visible. */
    display_rect(3, 29, LCD_WIDTH - 6, 14, COLOR_ACCENT);
    char visible[25];
    size_t n = k->length > 23 ? 23 : k->length;
    memcpy(visible, k->text + k->length - n, n);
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
    static const char *const controls[] = {"abc", "123", "Space", "Del", "OK"};
    static const int x[] = {0, 29, 58, 93, 122};
    static const int width[] = {28, 28, 34, 28, 38};
    for (int c = 0; c < 5; c++) {
        const char *label = controls[c];
        bool selected = k->row == 4 && k->column == c;
        uint16_t fg = selected ? COLOR_ON_ACCENT : c == 4 ? COLOR_ACCENT : COLOR_TEXT;
        display_fill_rect(x[c], 109, width[c], 18, selected ? COLOR_ACCENT : COLOR_SURFACE);
        display_text(x[c] + (width[c] - display_text_width(label, 1)) / 2, 114, fg, 1, label);
    }
#endif
}

static void draw(void)
{
    if (gameplay()) {
        active->draw();
        display_flush();
        return;
    }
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
#if LCD_HEIGHT_COMPACT
    ui_text_center(8,COLOR_ACCENT,1,"XiaoMiao Shell");
    ui_text_center(28,COLOR_TEXT,1,"Starting...");
    ui_text_center(44,COLOR_MUTED,1,FIRMWARE_VERSION);

#else
    ui_text_center(40, COLOR_ACCENT, 2, "XiaoMiao");
    ui_text_center(60, COLOR_TEXT, 1, "Shell");
    ui_text_center(96, COLOR_MUTED, 1, "Starting...");
    ui_text_center(108, COLOR_MUTED, 1, FIRMWARE_VERSION);
#endif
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
    bool was_gameplay = gameplay();
    /* Sample held keys before running a game frame. Drain releases after mode
       changes so the pause chord cannot become a menu B-click. */
    if (was_gameplay || drain_keys) {
        buttons_poll(now, NULL, NULL);
        if (!any_key_pressed()) drain_keys = false;
        if (active && active->tick) active->tick(now);
        if (was_gameplay != gameplay()) drain_keys = true;
        draw();
        return;
    }
    if (active && active->tick) active->tick(now);
    bool input = false;
    buttons_poll(now, on_input, &input);
    if (was_gameplay != gameplay()) drain_keys = true;
    if (!input && now - last_frame < FRAME_INTERVAL_MS) return;
    last_frame = now;
    draw();
}
