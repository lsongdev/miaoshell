#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 2048 on a 4x4 board. Tiles hold exponents: 0 empty, 1 = 2, 2 = 4, ... */

#define T48_SIZE 4

typedef enum { T48_UP, T48_DOWN, T48_LEFT, T48_RIGHT } t48_dir_t;

typedef struct {
    uint8_t tiles[T48_SIZE][T48_SIZE];
    uint32_t score, rng;
    bool won;   /* Reached 2048; play may continue. */
} t48_t;

void t48_init(t48_t *g, uint32_t seed);
/* Slides and merges; adds a new tile and returns true if anything moved. */
bool t48_move(t48_t *g, t48_dir_t dir);
bool t48_can_move(const t48_t *g);
uint32_t t48_value(uint8_t exponent);

#ifdef __cplusplus
}
#endif
