#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* Exact integer replication, preserving the input pixels' byte order.
   Caller provides width * rows * scale * scale output pixels. */
static inline void pixel_scale_rgb565(const uint16_t *source, size_t width,
                                     size_t rows, unsigned scale, uint16_t *out)
{
    if (!scale) return;
    size_t output_width = width * scale;
    for (size_t y = 0; y < rows; y++) {
        uint16_t *line = out;
        for (size_t x = 0; x < width; x++)
            for (unsigned repeat = 0; repeat < scale; repeat++) *out++ = source[y * width + x];
        for (unsigned repeat = 1; repeat < scale; repeat++, out += output_width)
            memcpy(out, line, output_width * sizeof(*out));
    }
}
