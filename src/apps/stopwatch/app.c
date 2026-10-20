#include <stdio.h>
#include "ui/shell.h"
#include "ui/theme.h"
#include "ui/widgets.h"
#include "hal/hardware.h"
#include "apps/stopwatch/stopwatch.h"

enum { ACTION, RESET, ITEM_COUNT };
static stopwatch_t watch;
static int selected;

static void init(void) { stopwatch_init(&watch); }
static void enter(void) { selected = ACTION; }
static void tick(uint32_t now) { stopwatch_tick(&watch, now); }

static bool input(shell_key_t key)
{
    int count = watch.state == STOPWATCH_LIMIT ? 1 : ITEM_COUNT;
    if (watch.state == STOPWATCH_LIMIT) selected = ACTION;
    if (key == KEY_UP) selected = ui_menu_move(selected, count, -1);
    else if (key == KEY_DOWN) selected = ui_menu_move(selected, count, 1);
    else if (key == KEY_A) {
        if (selected == RESET || watch.state == STOPWATCH_LIMIT) stopwatch_reset(&watch);
        else if (watch.state == STOPWATCH_RUNNING) stopwatch_pause(&watch, hardware_millis());
        else stopwatch_start(&watch, hardware_millis());
    } else return false;
    return true;
}

static void draw(void)
{
    static tm_option options[ITEM_COUNT];
    const char *const states[] = {"Ready", "Running", "Paused", "Limit reached"};
    const char *const actions[] = {"Start", "Pause", "Resume", "Reset"};
    unsigned seconds = watch.elapsed_ms / 1000;
    char time[9], fraction[4];
    snprintf(time, sizeof(time), "%02u:%02u:%02u", seconds / 3600 % 100,
             seconds / 60 % 60, seconds % 60);
    snprintf(fraction, sizeof(fraction), ".%02u", (unsigned)(watch.elapsed_ms / 10 % 100));
#if LCD_HEIGHT_COMPACT
    char compact[16];
    snprintf(compact,sizeof(compact),"%s%s",time,fraction);
    ui_text_center(UI_CONTENT_Y,COLOR_TEXT,1,compact);
    (void)states;
#else
    ui_text_center_fit(UI_LAYOUT_Y(28), COLOR_TEXT, 3, time);
    ui_text_center(UI_LAYOUT_Y(59), COLOR_ACCENT, 2, fraction);
    ui_text_center(UI_LAYOUT_Y(81), COLOR_MUTED, 1, states[watch.state]);
#endif
    options[ACTION] = (tm_option){.text = actions[watch.state]};
    options[RESET] = (tm_option){.text = "Reset"};
    if (watch.state == STOPWATCH_LIMIT) selected = ACTION;
    const int menu_y=LCD_HEIGHT_COMPACT ? UI_CONTENT_Y+12 : UI_LAYOUT_Y(96);
    ui_menu(menu_y, LCD_HEIGHT - menu_y, watch.state == STOPWATCH_LIMIT ? 1 : ITEM_COUNT, selected, options);
}

const app_t stopwatch_app = {.title = "Stopwatch", .init = init, .enter = enter,
                             .input = input, .draw = draw, .background_tick = tick};
