/* Games: Snake and 2048. Best scores are kept in NVS. */
#include <stdio.h>
#include <string.h>
#include "ui/app.h"
#include "ui/theme.h"
#include "ui/widgets.h"
#include "hal/display.h"
#include "hal/hardware.h"
#include "games/snake.h"
#include "games/twenty48.h"
#include "esp_system.h"
#include "nvs.h"

#define NVS_NAMESPACE "games"

typedef enum { PAGE_MENU, PAGE_SNAKE, PAGE_2048 } page_t;
typedef enum { GAME_SNAKE, GAME_2048, GAME_COUNT } game_t;
typedef enum { SNAKE_READY, SNAKE_PLAYING, SNAKE_PAUSED, SNAKE_OVER } snake_state_t;

static const char *const best_keys[GAME_COUNT] = {"snake_best", "t48_best"};
static uint32_t best[GAME_COUNT];

static page_t page;
static int selected;
static uint32_t beep_until;

static snake_t snake;
static snake_state_t snake_state;
static uint32_t last_step;

static t48_t board;
static bool board_started;

/* ---- Persistence and sound ------------------------------------------------- */

static void save_best(game_t game)
{
    nvs_handle_t h;
    if (nvs_open(NVS_NAMESPACE, NVS_READWRITE, &h) != ESP_OK) return;
    if (nvs_set_u32(h, best_keys[game], best[game]) == ESP_OK) nvs_commit(h);
    nvs_close(h);
}

static void record_score(game_t game, uint32_t score)
{
    if (score <= best[game]) return;
    best[game] = score;
    save_best(game);
}

static void beep(int frequency, uint32_t ms)
{
    buzzer_play(frequency);
    beep_until = hardware_millis() + ms;
    if (!beep_until) beep_until = 1;
}

/* ---- Snake ----------------------------------------------------------------- */

#define SNAKE_X 2
#define SNAKE_Y 28
#define SNAKE_CELL 6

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
    case SNAKE_ATE: beep(1400, 25); break;
    case SNAKE_DIED:
    case SNAKE_WON:
        snake_state = SNAKE_OVER;
        record_score(GAME_SNAKE, snake.score);
        beep(220, 300);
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
    display_fill_rect(26, 54, 108, 42, COLOR_BG);
    display_rect(26, 54, 108, 42, color);
    ui_text_center(62, color, 1, title);
    if (detail) ui_text_center(78, COLOR_MUTED, 1, detail);
}

static void draw_snake(void)
{
    char text[24];
    snprintf(text, sizeof(text), "Score %u", (unsigned)snake.score);
    display_text(UI_MARGIN, 18, COLOR_TEXT, 1, text);
    snprintf(text, sizeof(text), "Best %u", (unsigned)best[GAME_SNAKE]);
    display_text(LCD_WIDTH - UI_MARGIN - display_text_width(text, 1), 18, COLOR_MUTED, 1, text);

    display_rect(SNAKE_X - 1, SNAKE_Y - 1, SNAKE_COLS * SNAKE_CELL + 2, SNAKE_ROWS * SNAKE_CELL + 2, COLOR_DIVIDER);
    int fx = SNAKE_X + snake.food % SNAKE_COLS * SNAKE_CELL, fy = SNAKE_Y + snake.food / SNAKE_COLS * SNAKE_CELL;
    display_fill_rect(fx + 1, fy + 1, 3, 3, COLOR_WARNING);
    display_fill_rect(fx, fy + 2, 5, 1, COLOR_WARNING);
    display_fill_rect(fx + 2, fy, 1, 5, COLOR_WARNING);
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

/* ---- 2048 ------------------------------------------------------------------ */

#define T48_X 4
#define T48_Y 18
#define T48_CELL 26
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
    record_score(GAME_2048, board.score);
    if (board.won && !won) beep(1800, 120);
    else if (!t48_can_move(&board)) beep(220, 300);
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
            display_text_fit(x + (T48_CELL - w) / 2, y + 10, T48_CELL - 2,
                             e >= 6 ? COLOR_ON_ACCENT : COLOR_TEXT, 1, value);
        }
    }

    char value[12];
    display_text(T48_PANEL_X, 22, COLOR_MUTED, 1, "Score");
    snprintf(value, sizeof(value), "%u", (unsigned)board.score);
    display_text_fit(T48_PANEL_X, 33, LCD_WIDTH - T48_PANEL_X - 2, COLOR_TEXT, 1, value);
    display_text(T48_PANEL_X, 52, COLOR_MUTED, 1, "Best");
    snprintf(value, sizeof(value), "%u", (unsigned)best[GAME_2048]);
    display_text_fit(T48_PANEL_X, 63, LCD_WIDTH - T48_PANEL_X - 2, COLOR_TEXT, 1, value);
    if (!t48_can_move(&board)) {
        display_text(T48_PANEL_X, 88, COLOR_DANGER, 1, "Game");
        display_text(T48_PANEL_X, 98, COLOR_DANGER, 1, "over");
        display_text(T48_PANEL_X, 114, COLOR_MUTED, 1, "A:New");
    } else if (board.won) {
        display_text(T48_PANEL_X, 88, COLOR_WARNING, 1, "2048!");
    }
}

/* ---- Menu and app hooks ---------------------------------------------------- */

static void draw_menu(void)
{
    static tm_option options[GAME_COUNT];
    static char values[GAME_COUNT][20];
    static const char *const names[] = {"Snake", "2048"};
    for (int i = 0; i < GAME_COUNT; i++) {
        snprintf(values[i], sizeof(values[i]), "Best %u", (unsigned)best[i]);
        options[i] = (tm_option){.text = names[i], .kind = TM_OPTION_TEXT,
                                  .content = values[i], .mark = ' '};
    }
    ui_menu(UI_LIST_Y, GAME_COUNT * UI_ROW_H, GAME_COUNT, selected, options);
}

static void init(void)
{
    nvs_handle_t h;
    if (nvs_open(NVS_NAMESPACE, NVS_READONLY, &h) != ESP_OK) return;
    for (int i = 0; i < GAME_COUNT; i++) nvs_get_u32(h, best_keys[i], &best[i]);
    nvs_close(h);
}

static void enter(void)
{
    page = PAGE_MENU;
}

static void leave(void)
{
    buzzer_stop();
    beep_until = 0;
}

static void tick(uint32_t now)
{
    if (beep_until && (int32_t)(now - beep_until) >= 0) { buzzer_stop(); beep_until = 0; }
    if (page == PAGE_SNAKE) snake_tick(now);
}

static bool input(shell_key_t key)
{
    if (page != PAGE_MENU) {
        if (key == KEY_B) {
            /* Both games keep their state; Snake pauses so it can be resumed. */
            if (page == PAGE_SNAKE && snake_state == SNAKE_PLAYING) snake_state = SNAKE_PAUSED;
            page = PAGE_MENU;
        } else if (page == PAGE_SNAKE) {
            snake_input(key);
        } else {
            board_input(key);
        }
        return true;
    }
    if (key == KEY_B) return false;
    if (key == KEY_UP) selected = ui_menu_move(selected, GAME_COUNT, -1);
    if (key == KEY_DOWN) selected = ui_menu_move(selected, GAME_COUNT, 1);
    if (key == KEY_A || key == KEY_RIGHT) {
        if (selected == GAME_SNAKE) {
            if (snake_state == SNAKE_OVER || !snake.alive || snake.length == 0) snake_new();
            page = PAGE_SNAKE;
        } else {
            if (!board_started) board_new();
            page = PAGE_2048;
        }
    }
    return true;
}

static void draw(void)
{
    switch (page) {
    case PAGE_SNAKE: draw_snake(); break;
    case PAGE_2048: draw_board(); break;
    default: draw_menu(); break;
    }
}

const app_t games_app = {
    .title = "Games",
    .init = init,
    .enter = enter,
    .leave = leave,
    .tick = tick,
    .input = input,
    .draw = draw,
};
