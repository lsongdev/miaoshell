#include <stdio.h>
#include "apps/app.h"
#include "ui/theme.h"
#include "ui/widgets.h"
#include "hal/display/display.h"
#include "hal/hardware.h"
#include "apps/shared/game_feedback.h"
#include "esp_system.h"
#include "apps/snake/snake.h"

typedef enum { SNAKE_READY, SNAKE_PLAYING, SNAKE_PAUSED, SNAKE_OVER } snake_state_t;
static snake_t snake;
static snake_state_t snake_state;
static uint32_t last_step;
static game_feedback_t feedback;

#define SNAKE_CELL ((LCD_WIDTH - 4) / SNAKE_COLS)
#define SNAKE_X ((LCD_WIDTH - SNAKE_COLS * SNAKE_CELL) / 2)
/* Keep the bottom border visible on the 160x120 Core viewport. */
#define SNAKE_MAX_Y (LCD_HEIGHT - SNAKE_ROWS * SNAKE_CELL - 1)
#define SNAKE_Y (LCD_WIDTH < 160 ? (LCD_HEIGHT - SNAKE_ROWS * SNAKE_CELL) / 2 : \
    (UI_CENTERED_Y(28) < SNAKE_MAX_Y ? UI_CENTERED_Y(28) : SNAKE_MAX_Y))
#define SCORE_Y (LCD_WIDTH < 160 ? SNAKE_Y - 12 : UI_CENTERED_Y(18))

static void snake_new(void)
{
    snake_init(&snake, esp_random());
    snake_state = SNAKE_READY;
}

static void snake_tick(uint32_t now)
{
    if (snake_state != SNAKE_PLAYING || now - last_step < snake_interval_ms(&snake)) return;
    last_step = now;
    switch (snake_step(&snake)) {
    case SNAKE_ATE: game_feedback_beep(&feedback, 1400, 25); break;
    case SNAKE_DIED:
    case SNAKE_WON:
        snake_state = SNAKE_OVER;
        game_feedback_record(&feedback, snake.score);
        game_feedback_beep(&feedback, 220, 300);
        break;
    default: break;
    }
}

static void snake_input(shell_key_t key)
{
    static const snake_dir_t dirs[] = {
        [KEY_UP] = SNAKE_UP, [KEY_DOWN] = SNAKE_DOWN, [KEY_LEFT] = SNAKE_LEFT, [KEY_RIGHT] = SNAKE_RIGHT,
    };
    if (key <= KEY_RIGHT) {
        if (snake_state == SNAKE_OVER) return;
        snake_turn(&snake, dirs[key]);
        if (snake_state != SNAKE_PLAYING) { snake_state = SNAKE_PLAYING; last_step = hardware_millis(); }
    } else if (key == KEY_A) {
        if (snake_state == SNAKE_OVER) snake_new();
        else if (snake_state == SNAKE_PLAYING) snake_state = SNAKE_PAUSED;
        else { snake_state = SNAKE_PLAYING; last_step = hardware_millis(); }
    }
}

static void draw_overlay(const char *title, uint16_t color, const char *detail)
{
    int x = (LCD_WIDTH - 108) / 2;
    int y = LCD_WIDTH < 160 ? SNAKE_Y + (SNAKE_ROWS * SNAKE_CELL - 42) / 2 : UI_CENTERED_Y(54);
    display_fill_rect(x, y, 108, 42, COLOR_BG);
    display_rect(x, y, 108, 42, color);
    ui_text_center(y + 8, color, 1, title);
    if (detail) ui_text_center(y + 24, COLOR_MUTED, 1, detail);
}

static void draw_snake(void)
{
    char text[24];
    snprintf(text, sizeof(text), "Score %u", (unsigned)snake.score);
    display_text(UI_MARGIN, SCORE_Y, COLOR_TEXT, 1, text);
    snprintf(text, sizeof(text), "Best %u", (unsigned)feedback.best);
    display_text(LCD_WIDTH - UI_MARGIN - display_text_width(text, 1), SCORE_Y, COLOR_MUTED, 1, text);

    display_rect(SNAKE_X - 1, SNAKE_Y - 1, SNAKE_COLS * SNAKE_CELL + 2, SNAKE_ROWS * SNAKE_CELL + 2, COLOR_DIVIDER);
    int fx = SNAKE_X + snake.food % SNAKE_COLS * SNAKE_CELL, fy = SNAKE_Y + snake.food / SNAKE_COLS * SNAKE_CELL;
    int dot = SNAKE_CELL > 4 ? 3 : 1;
    display_fill_rect(fx + 1, fy + 1, dot, dot, COLOR_WARNING);
    display_fill_rect(fx, fy + (SNAKE_CELL - 1) / 2, SNAKE_CELL - 1, 1, COLOR_WARNING);
    display_fill_rect(fx + (SNAKE_CELL - 1) / 2, fy, 1, SNAKE_CELL - 1, COLOR_WARNING);
    for (uint16_t i = 0; i < snake.length; i++) {
        uint16_t cell = snake_segment(&snake, i);
        uint16_t color = i == 0 ? COLOR_TEXT : i % 2 ? COLOR_ACCENT : RGB565(56, 168, 148);
        display_fill_rect(SNAKE_X + cell % SNAKE_COLS * SNAKE_CELL, SNAKE_Y + cell / SNAKE_COLS * SNAKE_CELL,
                          SNAKE_CELL - 1, SNAKE_CELL - 1, color);
    }

    switch (snake_state) {
    case SNAKE_READY: draw_overlay("Snake", COLOR_ACCENT, "Press a direction"); break;
    case SNAKE_PAUSED: draw_overlay("Paused", COLOR_TEXT, "A to resume"); break;
    case SNAKE_OVER:
        draw_overlay(snake.length == SNAKE_CELLS ? "You win!" : "Game over", COLOR_DANGER, "A to retry");
        break;
    default: break;
    }
}

static void init(void) { game_feedback_init(&feedback, "snake_best"); }
static void enter(void)
{
    if (snake_state == SNAKE_OVER || !snake.alive || snake.length == 0) snake_new();
}
static void leave(void)
{
    if (snake_state == SNAKE_PLAYING) snake_state = SNAKE_PAUSED;
    game_feedback_stop(&feedback);
}
static void tick(uint32_t now)
{
    game_feedback_tick(&feedback, now);
    snake_tick(now);
}
static bool input(shell_key_t key)
{
    if (key == KEY_B) return false;
    snake_input(key);
    return true;
}
const app_t snake_app = {
    .title = "Snake", .init = init, .enter = enter, .leave = leave, .suspend = leave,
    .tick = tick, .input = input, .draw = draw_snake,
};
