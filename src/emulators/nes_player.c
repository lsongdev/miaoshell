#include "nes_player.h"
#include "nes_image.h"
#include <nes/nes.h>
#include <palettes.h>
#include <stdio.h>
#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
#endif

static nes_player_t *owner;

static void *bulk_alloc(size_t size, size_t reserve)
{
#ifdef ESP_PLATFORM
    void *p = heap_caps_malloc(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (p) return p;
    /* Budget the remaining video/core allocations and a runtime margin. */
    if (heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) < size + reserve)
        return NULL;
#else
    (void)reserve;
#endif
    return malloc(size);
}

static void draw_line(void *context, int source_y, const uint8_t *pixels)
{
    nes_player_t *p = context;
    /* Keep only the samples used by the LCD, with the same scaling as before. */
    int y = (source_y * NES_VIDEO_HEIGHT + NES_SCREEN_HEIGHT - 1) / NES_SCREEN_HEIGHT;
    if (y >= NES_VIDEO_HEIGHT || y * NES_SCREEN_HEIGHT / NES_VIDEO_HEIGHT != source_y) return;
    uint8_t *row = p->video + y * NES_VIDEO_WIDTH;
    for (int x = 0; x < NES_VIDEO_WIDTH; ++x)
        row[x] = pixels[x * NES_SCREEN_WIDTH / NES_VIDEO_WIDTH] & 63;
}

const char *nes_player_load(nes_player_t *p, const char *path)
{
    if (!p || !path) return "Invalid ROM path";
    if (owner && owner != p) return "NES already running";
    nes_player_close(p);
    FILE *fp = fopen(path, "rb");
    if (!fp) return "Cannot open ROM";
    const char *error = "Cannot read ROM";
    uint8_t header[16];
    nes_image_t info;
    if (fseek(fp, 0, SEEK_END)) goto done;
    long length = ftell(fp);
    if (length < 16 || fseek(fp, 0, SEEK_SET)) { error = "Invalid ROM size"; goto done; }
    if (fread(header, 1, 16, fp) != 16) goto done;
    error = nes_image_parse(header, (size_t)length, &info);
    if (error) goto done;
    const size_t video_bytes = NES_VIDEO_WIDTH * NES_VIDEO_HEIGHT;
    /* ~15 KiB for cartridge/core RAM, plus filesystem/runtime headroom. */
    const size_t core_reserve = 20 * 1024;
#ifdef ESP_PLATFORM
    printf("NES: ROM %ld bytes, free heap %u, largest block %u bytes\n", length,
        (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
        (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
#endif
    p->image = bulk_alloc((size_t)length, video_bytes + core_reserve);
    if (!p->image) { error = "Not enough ROM memory"; goto done; }
    memcpy(p->image, header, 16);
    if (fread(p->image + 16, 1, (size_t)length - 16, fp) != (size_t)length - 16) {
        error = "SD ROM read failed";
        goto done;
    }
    /* Preallocate framebuffer before entering the single-instance core. */
    p->video = bulk_alloc(video_bytes, core_reserve);
    if (!p->video) { error = "Not enough video memory"; goto done; }
    memset(p->video, 0, video_bytes);
    owner = p;
    if (!nes_init(SYS_DETECT, 8000, false, NULL)) { error = "NES init failed"; goto done; }
    rom_t *cart = rom_loadmem(p->image, (size_t)length);
    if (!cart) { error = "Not enough cartridge RAM"; goto done; }
    if (nes_insertcart(cart)) { error = "Cartridge init failed"; goto done; }
    if (info.trainer) memcpy(cart->prg_ram + 0x1000, p->image + 16, 512);
    nes_setvideo(p->scanline, draw_line, p);
    p->refresh_rate = nes_getptr()->refresh_rate;
    for (int i = 0; i < 64; ++i) {
        const uint8_t *rgb = &nes_palettes[0][i * 3];
        p->palette[i] = ((rgb[0] >> 3) << 11) | ((rgb[1] >> 2) << 5) | (rgb[2] >> 3);
    }
    p->loaded = true;
    error = NULL;
done:
    if (fclose(fp) && !error) error = "SD close failed";
    if (error) nes_player_close(p);
    return error;
}

void nes_player_close(nes_player_t *p)
{
    if (!p) return;
    if (owner == p) {
        nes_shutdown();
        owner = NULL;
    }
    free(p->video);
    free(p->image);
    memset(p, 0, sizeof(*p));
}

void nes_player_frame(nes_player_t *p, uint8_t buttons, bool draw)
{
    if (owner != p || !p->loaded) return;
    nf_input_update(0, buttons);
    nes_emulate(draw);
}

void nes_player_row(const nes_player_t *p, int y, uint16_t row[160])
{
    memset(row, 0, 160 * sizeof(*row));
    if (!p->loaded || y < 0 || y >= 128) return;
    const uint8_t *src = p->video + y * NES_VIDEO_WIDTH;
    for (int x = 0; x < NES_VIDEO_WIDTH; ++x)
        row[x + 12] = p->palette[src[x]];
}
