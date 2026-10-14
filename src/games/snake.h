#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Classic Snake on a walled grid. Pure C; randomness comes from `seed`. */

#define SNAKE_COLS 26
#define SNAKE_ROWS 16
#define SNAKE_CELLS (SNAKE_COLS * SNAKE_ROWS)

typedef enum { SNAKE_UP, SNAKE_DOWN, SNAKE_LEFT, SNAKE_RIGHT } snake_dir_t;
typedef enum { SNAKE_MOVED, SNAKE_ATE, SNAKE_DIED, SNAKE_WON } snake_event_t;

typedef struct {
    uint16_t body[SNAKE_CELLS];      /* Ring buffer of cell indices, head first. */
    bool occupied[SNAKE_CELLS];
    uint16_t head, length, food;
    snake_dir_t dir, next_dir;
    bool alive;
    uint32_t score, rng;
} snake_t;

void snake_init(snake_t *s, uint32_t seed);
/* Queues a turn for the next step; reversing onto the body is ignored. */
void snake_turn(snake_t *s, snake_dir_t dir);
snake_event_t snake_step(snake_t *s);
/* i-th body segment (0 = head) as a cell index. */
uint16_t snake_segment(const snake_t *s, uint16_t i);
/* Milliseconds between steps; speeds up as the score grows. */
uint32_t snake_interval_ms(const snake_t *s);

#ifdef __cplusplus
}
#endif
