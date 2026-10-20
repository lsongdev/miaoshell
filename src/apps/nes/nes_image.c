#include "nes_image.h"
#include <string.h>

const char *nes_image_parse(const uint8_t h[16], size_t size, nes_image_t *out)
{
    if (!h || !out || size < 16 || memcmp(h, "NES\x1a", 4)) return "Invalid NES header";
    if ((h[7] & 0x0c) == 0x08) return "NES 2.0 unsupported";
    if (h[7] & 0x0f) return "Console unsupported";
    /* Reject ambiguous legacy headers rather than guess mapper/RAM sizes. */
    for (int i = 10; i < 16; ++i)
        if (h[i]) return "Dirty NES header";
    if (!h[4]) return "Missing PRG ROM";
    if (h[8] > 1) return "Extra PRG RAM unsupported";
    nes_image_t img = {
        .prg_size = (size_t)h[4] * 16384,
        .chr_size = (size_t)h[5] * 8192,
        .mapper = (h[6] >> 4) | (h[7] & 0xf0),
        .trainer = (h[6] & 4) != 0, .battery = (h[6] & 2) != 0,
        .vertical = (h[6] & 1) != 0, .four_screen = (h[6] & 8) != 0,
        .pal = (h[9] & 1) != 0,
    };
    switch (img.mapper) {
    case 0:
        if (h[4] > 2 || h[5] > 1) return "Invalid NROM banks";
        break;
    case 1:
        if (h[4] < 2) return "Invalid MMC1 banks";
        break;
    case 2:
        if (h[4] < 2 || h[5]) return "Invalid UxROM banks";
        break;
    case 3:
        if (h[4] > 2 || !h[5]) return "Invalid CNROM banks";
        break;
    case 4:
        if (h[4] < 2) return "Invalid MMC3 banks";
        break;
    case 7:
        if (h[4] < 2 || (h[4] & 1) || h[5]) return "Invalid AxROM banks";
        break;
    default: return "Mapper unsupported";
    }
    img.offset = 16 + (img.trainer ? 512 : 0);
    img.image_size = img.offset + img.prg_size + img.chr_size;
    if (size < img.image_size) return "Truncated NES ROM";
    if (size != img.image_size) return "Unexpected ROM data";
    if (size > 2 * 1024 * 1024) return "ROM exceeds 2 MiB";
    *out = img;
    return NULL;
}
