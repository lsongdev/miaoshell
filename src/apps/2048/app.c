#include <stdio.h>
#include "apps/app.h"
#include "ui/theme.h"
#include "ui/widgets.h"
#include "hal/display/display.h"
#include "hal/hardware.h"
#include "apps/shared/game_feedback.h"
#include "esp_system.h"
#include "apps/2048/twenty48.h"

static t48_t board;
static bool board_started;
static game_feedback_t feedback;

#define T48_NARROW (LCD_WIDTH < 160)
#define T48_X (T48_NARROW ? (LCD_WIDTH - T48_SIZE * T48_CELL - (T48_SIZE - 1) * T48_GAP) / 2 : 4)
#define T48_Y (T48_NARROW ? UI_CONTENT_Y + 15 : UI_CENTERED_Y(18))
#define T48_CELL (LCD_HEIGHT < 128 ? 24 : 26)
#define T48_GAP 2
#define T48_PANEL_X 118

static void board_new(void)
{
    t48_init(&board, esp_random());
    board_started = true;
}

static void board_input(shell_key_t key)
{
    static const t48_dir_t dirs[] = {
        [KEY_UP] = T48_UP, [KEY_DOWN] = T48_DOWN, [KEY_LEFT] = T48_LEFT, [KEY_RIGHT] = T48_RIGHT,
    };
    bool over = !t48_can_move(&board);
    if (key == KEY_A && over) { board_new(); return; }
    if (key > KEY_RIGHT || over) return;
    bool won = board.won;
    if (!t48_move(&board, dirs[key])) return;
    game_feedback_record(&feedback, board.score);
    if (board.won && !won) game_feedback_beep(&feedback, 1800, 120);
    else if (!t48_can_move(&board)) game_feedback_beep(&feedback, 220, 300);
}

static uint16_t tile_color(uint8_t exponent)
{
    static const uint16_t colors[] = {
        COLOR_SURFACE, RGB565(52, 60, 72), RGB565(68, 80, 96), RGB565(40, 120, 110),
        RGB565(48, 150, 130), RGB565(60, 180, 150), COLOR_ACCENT, RGB565(200, 170, 60),
        RGB565(220, 160, 50), RGB565(235, 140, 50), RGB565(240, 110, 60), COLOR_DANGER,
    };
    return colors[exponent < sizeof(colors) / sizeof(colors[0]) ? exponent : sizeof(colors) / sizeof(colors[0]) - 1];
}

static void draw_board(void)
{
    for (int r = 0; r < T48_SIZE; r++) {
        for (int c = 0; c < T48_SIZE; c++) {
            uint8_t e = board.tiles[r][c];
            int x = T48_X + c * (T48_CELL + T48_GAP), y = T48_Y + r * (T48_CELL + T48_GAP);
            display_fill_rect(x, y, T48_CELL, T48_CELL, tile_color(e));
            if (!e) continue;
            char value[8];
            snprintf(value, sizeof(value), "%u", (unsigned)t48_value(e));
            int w = display_text_width(value, 1);
            if (w > T48_CELL - 2) w = T48_CELL - 2;
            display_text_fit(x + (T48_CELL - w) / 2, y + 10, w,
                             e >= 6 ? COLOR_ON_ACCENT : COLOR_TEXT, 1, value);
        }
    }

    char value[16];
    if (T48_NARROW) {
        snprintf(value, sizeof(value), "S:%u", (unsigned)board.score);
        display_text_fit(UI_MARGIN, UI_CONTENT_Y, LCD_WIDTH / 2 - UI_MARGIN, COLOR_TEXT, 1, value);
        snprintf(value, sizeof(value), "B:%u", (unsigned)feedback.best);
        display_text_fit(LCD_WIDTH / 2, UI_CONTENT_Y, LCD_WIDTH / 2 - UI_MARGIN, COLOR_MUTED, 1, value);
        if (!t48_can_move(&board)) ui_text_center(LCD_HEIGHT - 11, COLOR_DANGER, 1, "Game over A:New");
        else if (board.won) ui_text_center(LCD_HEIGHT - 11, COLOR_WARNING, 1, "2048!");
        return;
    }
    display_text(T48_PANEL_X, UI_CENTERED_Y(22), COLOR_MUTED, 1, "Score");
    snprintf(value, sizeof(value), "%u", (unsigned)board.score);
    display_text_fit(T48_PANEL_X, UI_CENTERED_Y(33), LCD_WIDTH - T48_PANEL_X - 2, COLOR_TEXT, 1, value);
    display_text(T48_PANEL_X, UI_CENTERED_Y(52), COLOR_MUTED, 1, "Best");
    snprintf(value, sizeof(value), "%u", (unsigned)feedback.best);
    display_text_fit(T48_PANEL_X, UI_CENTERED_Y(63), LCD_WIDTH - T48_PANEL_X - 2, COLOR_TEXT, 1, value);
    if (!t48_can_move(&board)) {
        display_text(T48_PANEL_X, UI_CENTERED_Y(88), COLOR_DANGER, 1, "Game");
        display_text(T48_PANEL_X, UI_CENTERED_Y(98), COLOR_DANGER, 1, "over");
        display_text(T48_PANEL_X, UI_CENTERED_Y(114), COLOR_MUTED, 1, "A:New");
    } else if (board.won) {
        display_text(T48_PANEL_X, UI_CENTERED_Y(88), COLOR_WARNING, 1, "2048!");
    }
}

static void init(void) { game_feedback_init(&feedback, "t48_best"); }
static void enter(void) { if (!board_started) board_new(); }
static void leave(void) { game_feedback_stop(&feedback); }
static void tick(uint32_t now) { game_feedback_tick(&feedback, now); }
static bool input(shell_key_t key)
{
    if (key == KEY_B) return false;
    board_input(key);
    return true;
}
const app_t twenty48_app = {
    .title = "2048", .init = init, .enter = enter, .leave = leave, .suspend = leave,
    .tick = tick, .input = input, .draw = draw_board,
};
