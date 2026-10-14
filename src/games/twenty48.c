#include "twenty48.h"
#include <string.h>

#define WIN_EXPONENT 11   /* 2^11 = 2048 */

static uint32_t next_random(uint32_t *state)
{
    uint32_t x = *state ? *state : 0x9e3779b9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return *state = x;
}

uint32_t t48_value(uint8_t exponent) { return exponent ? 1u << exponent : 0; }

static void spawn(t48_t *g)
{
    int empty = 0;
    for (int r = 0; r < T48_SIZE; r++)
        for (int c = 0; c < T48_SIZE; c++) empty += !g->tiles[r][c];
    if (!empty) return;
    int n = (int)(next_random(&g->rng) % (uint32_t)empty);
    uint8_t exponent = next_random(&g->rng) % 10 ? 1 : 2;   /* 90% a 2, 10% a 4 */
    for (int r = 0; r < T48_SIZE; r++)
        for (int c = 0; c < T48_SIZE; c++)
            if (!g->tiles[r][c] && !n--) { g->tiles[r][c] = exponent; return; }
}

void t48_init(t48_t *g, uint32_t seed)
{
    memset(g, 0, sizeof(*g));
    g->rng = seed;
    spawn(g);
    spawn(g);
}

/* Cell `i` of line `line`, read in the direction tiles slide towards. */
static uint8_t *cell(t48_t *g, t48_dir_t dir, int line, int i)
{
    switch (dir) {
    case T48_LEFT: return &g->tiles[line][i];
    case T48_RIGHT: return &g->tiles[line][T48_SIZE - 1 - i];
    case T48_UP: return &g->tiles[i][line];
    default: return &g->tiles[T48_SIZE - 1 - i][line];
    }
}

bool t48_move(t48_t *g, t48_dir_t dir)
{
    bool moved = false;
    for (int line = 0; line < T48_SIZE; line++) {
        uint8_t packed[T48_SIZE] = {0};
        int n = 0;
        bool merged = false;   /* The previous packed tile came from a merge. */
        for (int i = 0; i < T48_SIZE; i++) {
            uint8_t v = *cell(g, dir, line, i);
            if (!v) continue;
            if (n && packed[n - 1] == v && !merged) {
                packed[n - 1]++;
                g->score += t48_value(packed[n - 1]);
                if (packed[n - 1] >= WIN_EXPONENT) g->won = true;
                merged = true;
            } else {
                packed[n++] = v;
                merged = false;
            }
        }
        for (int i = 0; i < T48_SIZE; i++) {
            uint8_t *p = cell(g, dir, line, i);
            if (*p != packed[i]) { *p = packed[i]; moved = true; }
        }
    }
    if (moved) spawn(g);
    return moved;
}

bool t48_can_move(const t48_t *g)
{
    for (int r = 0; r < T48_SIZE; r++) {
        for (int c = 0; c < T48_SIZE; c++) {
            uint8_t v = g->tiles[r][c];
            if (!v) return true;
            if (c + 1 < T48_SIZE && g->tiles[r][c + 1] == v) return true;
            if (r + 1 < T48_SIZE && g->tiles[r + 1][c] == v) return true;
        }
    }
    return false;
}
