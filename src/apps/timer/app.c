#include <stdio.h>
#include "ui/shell.h"
#include "ui/theme.h"
#include "ui/widgets.h"
#include "hal/display/display.h"
#include "hal/hardware.h"
#include "apps/timer/countdown.h"

enum { DURATION, ACTION, RESET, ITEM_COUNT };
#define SIMPLE_DURATION_EDITOR (BOARD_TWO_BUTTONS || LCD_WIDTH < 160)
static countdown_t timer;
static int selected = ACTION;
static bool editing;
static tm_ui editor;
static uint8_t buffer[LCD_WIDTH * ((LCD_HEIGHT + 7) / 8)];
static tm_list_page background;
#if SIMPLE_DURATION_EDITOR
static tm_value_popup picker;
#else
static tm_digit_popup picker;
#endif
static uint32_t last_edit;

static void format_time(char out[6], uint32_t ms)
{
    unsigned seconds = (ms + 999) / 1000;
    if (seconds > COUNTDOWN_MAX_SECONDS) seconds = COUNTDOWN_MAX_SECONDS;
    snprintf(out, 6, "%02u:%02u", seconds / 60, seconds % 60);
}

static void init(void) { countdown_init(&timer); }
static void enter(void) { selected = ACTION; editing = false; }
static void finished(void)
{
    buzzer_alert();
    shell_notify("Timer finished");
}
static void tick(uint32_t now)
{
    if (countdown_tick(&timer, now)) finished();
}

static bool picker_event(const tm_page *page, tm_msg msg)
{
    (void)page;
    if (msg == TM_MSG_CLICK) {
        countdown_set(&timer, picker.val);
        buzzer_alert_stop();
        return true;
    }
    if (msg == TM_MSG_RETURN) return true;
#if SIMPLE_DURATION_EDITOR
    if (msg==TM_MSG_UP || msg==TM_MSG_DOWN)
        tm_value_popup_step(&picker,msg==TM_MSG_UP ? 1 : -1);
#else
    if (msg == TM_MSG_LEFT || msg == TM_MSG_RIGHT)
        tm_digit_popup_move_digit(&picker, msg == TM_MSG_RIGHT);
    if (msg == TM_MSG_UP || msg == TM_MSG_DOWN)
        tm_digit_popup_change_digit(&picker, msg == TM_MSG_UP ? 1 : -1);
#endif
    return false;
}

static void edit_duration(void)
{
    if (timer.state == COUNTDOWN_RUNNING || timer.state == COUNTDOWN_PAUSED) {
        shell_notify("Reset timer to edit");
        return;
    }
    static tm_option context[] = {{.text = "Duration (seconds)"}};
    ui_context_init(&editor, buffer, LCD_HEIGHT);
    tm_list_page_init(&background, &editor, 1, context, TM_LIST_NORMAL, NULL);
    background.page.methods->in_para_init(&background);
    tm_list_page_select(&background, 0);
#if SIMPLE_DURATION_EDITOR
    tm_value_popup_init(&picker,&editor,"Seconds",timer.duration_ms/1000,
                        1,COUNTDOWN_MAX_SECONDS,1,false,false,picker_event);
#else
    tm_digit_popup_init(&picker, &editor, "Seconds", timer.duration_ms / 1000,
                        TM_DECIMALS_0, 1, COUNTDOWN_MAX_SECONDS, false, false, picker_event);
#endif
    tm_page_set_auto_input(&picker.page, false);
    tm_jump_to_page(&background, &picker);
    editing = true;
    last_edit = hardware_millis();
}

static bool input(shell_key_t key)
{
    if (editing) {
        static const tm_msg messages[] = {TM_MSG_UP, TM_MSG_DOWN, TM_MSG_LEFT, TM_MSG_RIGHT,
                                         TM_MSG_CLICK, TM_MSG_RETURN};
        if (key < KEY_NONE) tm_ui_send(&editor, messages[key]);
        return true;
    }
    if (key == KEY_UP) selected = ui_menu_move(selected, ITEM_COUNT, -1);
    else if (key == KEY_DOWN) selected = ui_menu_move(selected, ITEM_COUNT, 1);
    else if (key == KEY_A) {
        if (selected == DURATION) edit_duration();
        else if (selected == RESET) {
            countdown_reset(&timer);
            buzzer_alert_stop();
        } else if (timer.state == COUNTDOWN_RUNNING) {
            if (countdown_pause(&timer, hardware_millis())) finished();
        }
        else {
            buzzer_alert_stop();
            countdown_start(&timer, hardware_millis());
        }
    } else return false;
    return true;
}

static void draw(void)
{
    if (editing) {
        uint32_t now = hardware_millis(), elapsed = now - last_edit;
        last_edit = now;
        tm_ui_proc(&editor, elapsed > 1000 ? 1000 : elapsed);
#if !SIMPLE_DURATION_EDITOR
        if (tm_ui_current_page(&editor) == &picker.page && !picker.editing) {
            tm_digit_popup_toggle_editing(&picker);
            tm_ui_invalidate(&editor);
        }
    #endif
        if (tm_ui_current_page(&editor) == &background.page && editor.state == TM_STATE_PROC)
            editing = false;
        else { ui_bitmap(&editor.fb, 0); return; }
    }
    static tm_option options[ITEM_COUNT];
    static char duration[6];
    char remaining[6];
    const char *const states[] = {"Ready", "Running", "Paused", "Finished"};
    const char *const actions[] = {"Start", "Pause", "Resume", "Restart"};
    format_time(remaining, timer.remaining_ms);
    format_time(duration, timer.duration_ms);
#if LCD_HEIGHT_COMPACT
    ui_text_center(UI_CONTENT_Y,COLOR_TEXT,1,remaining);
    (void)states;
#else
    ui_text_center_fit(UI_LAYOUT_Y(27), timer.state == COUNTDOWN_FINISHED ? COLOR_ACCENT : COLOR_TEXT, 4, remaining);
    ui_text_center(UI_LAYOUT_Y(64), COLOR_MUTED, 1, states[timer.state]);
    ui_progress(UI_MARGIN, UI_LAYOUT_Y(75), LCD_WIDTH - 2 * UI_MARGIN, 2,
                (timer.duration_ms - timer.remaining_ms) * 100 / timer.duration_ms, COLOR_ACCENT);
#endif
    options[DURATION] = (tm_option){.text = "Duration", .kind = TM_OPTION_TEXT, .content = duration};
    options[ACTION] = (tm_option){.text = actions[timer.state]};
    options[RESET] = (tm_option){.text = "Reset"};
    const int menu_y=LCD_HEIGHT_COMPACT ? UI_CONTENT_Y+12 : UI_LAYOUT_Y(80);
    ui_menu(menu_y, LCD_HEIGHT - menu_y, ITEM_COUNT, selected, options);
}

const app_t timer_app = {.title = "Timer", .init = init, .enter = enter,
                         .input = input, .draw = draw, .background_tick = tick};
