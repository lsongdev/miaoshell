#include "snake.h"
#include <string.h>

static uint32_t next_random(uint32_t *state)
{
    /* xorshift32; a zero state would stay zero. */
    uint32_t x = *state ? *state : 0x9e3779b9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return *state = x;
}

uint16_t snake_segment(const snake_t *s, uint16_t i) { return s->body[(s->head + i) % SNAKE_CELLS]; }

static bool place_food(snake_t *s)
{
    uint16_t free_cells = SNAKE_CELLS - s->length;
    if (!free_cells) return false;
    uint32_t n = next_random(&s->rng) % free_cells;
    for (uint16_t cell = 0; cell < SNAKE_CELLS; cell++) {
        if (s->occupied[cell]) continue;
        if (!n--) { s->food = cell; return true; }
    }
    return false;
}

void snake_init(snake_t *s, uint32_t seed)
{
    memset(s, 0, sizeof(*s));
    s->rng = seed;
    s->alive = true;
    s->dir = s->next_dir = SNAKE_RIGHT;
    /* Three segments in the middle, heading right. */
    uint16_t row = SNAKE_ROWS / 2, col = SNAKE_COLS / 4;
    s->length = 3;
    for (uint16_t i = 0; i < s->length; i++) {
        uint16_t cell = row * SNAKE_COLS + col - i;
        s->body[i] = cell;
        s->occupied[cell] = true;
    }
    place_food(s);
}

static bool opposite(snake_dir_t a, snake_dir_t b)
{
    return (a == SNAKE_UP && b == SNAKE_DOWN) || (a == SNAKE_DOWN && b == SNAKE_UP) ||
           (a == SNAKE_LEFT && b == SNAKE_RIGHT) || (a == SNAKE_RIGHT && b == SNAKE_LEFT);
}

void snake_turn(snake_t *s, snake_dir_t dir)
{
    if (!opposite(dir, s->dir)) s->next_dir = dir;
}

snake_event_t snake_step(snake_t *s)
{
    if (!s->alive) return SNAKE_DIED;
    s->dir = s->next_dir;
    uint16_t head = snake_segment(s, 0);
    int col = head % SNAKE_COLS, row = head / SNAKE_COLS;
    switch (s->dir) {
    case SNAKE_UP: row--; break;
    case SNAKE_DOWN: row++; break;
    case SNAKE_LEFT: col--; break;
    case SNAKE_RIGHT: col++; break;
    }
    if (col < 0 || col >= SNAKE_COLS || row < 0 || row >= SNAKE_ROWS) {
        s->alive = false;
        return SNAKE_DIED;
    }
    uint16_t next = (uint16_t)(row * SNAKE_COLS + col);
    bool eating = next == s->food;
    uint16_t tail = snake_segment(s, s->length - 1);
    /* The tail moves away this step unless the snake grows. */
    if (s->occupied[next] && (eating || next != tail)) {
        s->alive = false;
        return SNAKE_DIED;
    }
    if (!eating) s->occupied[tail] = false;
    else s->length++;
    s->head = (uint16_t)((s->head + SNAKE_CELLS - 1) % SNAKE_CELLS);
    s->body[s->head] = next;
    s->occupied[next] = true;
    if (!eating) return SNAKE_MOVED;

    s->score++;
    if (!place_food(s)) {
        s->alive = false;
        return SNAKE_WON;
    }
    return SNAKE_ATE;
}

uint32_t snake_interval_ms(const snake_t *s)
{
    uint32_t speedup = s->score * 4;
    return speedup >= 90 ? 70 : 160 - speedup;
}
