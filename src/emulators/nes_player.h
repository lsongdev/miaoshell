#pragma once
#include <stdint.h>
#include <stdbool.h>

/* Bits follow the NES serial joypad order. */
enum {
    NES_KEY_A = 1, NES_KEY_B = 2, NES_KEY_SELECT = 4, NES_KEY_START = 8,
    NES_KEY_UP = 16, NES_KEY_DOWN = 32, NES_KEY_LEFT = 64, NES_KEY_RIGHT = 128,
};

enum { NES_VIDEO_WIDTH = 136, NES_VIDEO_HEIGHT = 128, NES_VIDEO_PITCH = 272 };

typedef struct {
    uint8_t *image, *video;
    uint8_t scanline[NES_VIDEO_PITCH];
    uint16_t palette[64];
    unsigned refresh_rate;
    bool loaded;
} nes_player_t;

/* The upstream core is single-instance: only one player may be loaded.
   All calls are owned by the UI task. Initialize context to zero. */
const char *nes_player_load(nes_player_t *player, const char *path);
void nes_player_close(nes_player_t *player);
void nes_player_frame(nes_player_t *player, uint8_t buttons, bool draw);
/* Aspect-preserving 136x128 centered in a 160x128 RGB565 row. */
void nes_player_row(const nes_player_t *player, int y, uint16_t row[160]);
