#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

typedef struct {
    size_t prg_size, chr_size, offset, image_size;
    uint8_t mapper;
    bool battery, trainer, vertical, four_screen, pal;
} nes_image_t;
/* Header validation before allocating or entering the core. NULL = success. */
const char *nes_image_parse(const uint8_t header[16], size_t file_size, nes_image_t *image);
